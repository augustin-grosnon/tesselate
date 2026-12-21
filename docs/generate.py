import argparse
import datetime
import json
import platform
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tests"))
from lsp import Client  # noqa: E402

EXAMPLES = (
    ("shapes", "docs/examples/shapes.tsl"),
    ("factorial", "tests/programs/valid/factorial.tsl"),
    ("arrays", "tests/programs/valid/array_param.tsl"),
)
INVALID = "tests/programs/invalid/operand_types.tsl"

PLACE = re.compile(r" ?[\w./-]+\.tsl:(\d+):(\d+)")
ALIAS = re.compile(r"^#(loc\d*) = (.*)$")
FUSED = re.compile(r" ?<#di_\w+>\[#(loc\d*)\]")
ALIAS_USE = re.compile(r" ?\[#(loc\d*)\]| ?#(loc\d*)\b")
DBG = re.compile(r",? !dbg !(\d+)")
META = re.compile(r"^!(\d+) = (?:distinct )?!(DILocation|DISubprogram)\((.*)\)$")
INSTRUCTION = re.compile(r"^\s+(?:%[\w.]+ = )?(?!br\b)[a-z]")


def run(command, **extra):
    return subprocess.run(command, capture_output=True, text=True, **extra)


def compile_stages(compiler, source, folder, level):
    base = folder / f"O{level}" / source.stem
    base.parent.mkdir(parents=True)
    result = run([compiler, "-g", f"-O{level}", "--emit=all", source.name, "-o", str(base)], cwd=source.parent)
    if result.returncode != 0:
        raise RuntimeError(result.stderr)
    executable = run([compiler, "-g", f"-O{level}", source.name, "-o", str(base.parent / "program")], cwd=source.parent)
    if executable.returncode != 0:
        raise RuntimeError(executable.stderr)
    return base


def positioned(lines, pattern):
    stage = []
    for line in lines:
        found = pattern.search(line)
        stage.append({"text": line, "lines": [int(found.group(1))] if found else []})
    return stage


def mlir_stage(path):
    lines = path.read_text().splitlines()
    aliases = {}
    for line in lines:
        if match := ALIAS.match(line):
            if place := PLACE.search(" " + match.group(2)):
                aliases[match.group(1)] = int(place.group(1))
    stage = []
    for line in lines:
        if line.startswith(("#loc", "#di_")):
            continue
        linked = {int(match.group(1)) for match in PLACE.finditer(line)}
        linked |= {aliases[name] for match in ALIAS_USE.finditer(line) for name in match.groups() if name in aliases}
        text = PLACE.sub("", FUSED.sub("", line)).replace(" [unknown]", "")
        text = ALIAS_USE.sub("", text)
        stage.append({"text": text, "lines": sorted(linked)})
    return stage


def llvm_stage(path):
    lines = path.read_text().splitlines()
    places = {}
    for line in lines:
        if match := META.match(line):
            if found := re.search(r"\bline: (\d+)", match.group(3)):
                places[match.group(1)] = int(found.group(1))
    stage = []
    for line in lines:
        if line.startswith("!") or line.startswith("; ModuleID") or line.startswith("source_filename"):
            continue
        linked = sorted({places[number] for number in DBG.findall(line) if number in places})
        stage.append({"text": DBG.sub("", line), "lines": linked})
    while stage and not stage[-1]["text"]:
        stage.pop()
    return stage


def machine_stage(path):
    output = run(["llvm-objdump", "-d", "-l", "-r", "--no-show-raw-insn", "-M", "intel", "--no-leading-addr", str(path)]).stdout
    stage = []
    current = 0
    for line in output.splitlines()[4:]:
        if match := re.match(r"^; .*\.tsl:(\d+)", line):
            current = int(match.group(1))
            continue
        if line.startswith("; ") or not line.strip():
            continue
        if match := re.search(r"R_X86_64_\w+\s+(\S+?)(?:-0x\d+)?$", line):
            if stage:
                name = match.group(1)
                stage[-1]["text"] = re.sub(r"(call|jmp)\s+0x\w+ <[^>]*>", rf"\1 {name}", stage[-1]["text"])
                stage[-1]["text"] = re.sub(r"\[rip\](?:\s+# 0x\w+ <[^>]*>)?", f"[rip + {name}]", stage[-1]["text"])
            continue
        if re.match(r"^<.*>:$", line):
            current = 0
            if stage:
                stage.append({"text": "", "lines": []})
            stage.append({"text": line, "lines": []})
            continue
        text = re.sub(r"\s+# 0x\w+ <[^>]*>$", "", line.strip())
        stage.append({"text": "  " + text.replace("\t", " ").strip(), "lines": [current] if current else []})
    return stage


GENERATED = ("print.", "init.", "dispatch.")
WRITE = re.compile(r"^\s+(?:tail )?call void @tsl_write_(\w+)\((.*)\)(?:, !dbg !(\d+))?$")
TEXT = re.compile(r'^@(text\.\d+) = .*c"(.*)"$')


def decode(text):
    return re.sub(r"\\([0-9A-Fa-f]{2})", lambda match: chr(int(match.group(1), 16)), text).rstrip("\0")


def constant(kind, argument, texts):
    if "%" in argument:
        return None
    value = argument.split()[-1]
    if kind == "text":
        return texts.get(value.lstrip("@"))
    if kind == "float":
        return repr(float(value))
    if kind == "bool":
        return value
    return str(int(value))


def folded_values(path):
    lines = path.read_text().splitlines()
    meta = {}
    texts = {}
    for line in lines:
        if match := re.match(r"^!(\d+) = (?:distinct )?!(\w+)\((.*)\)$", line):
            meta[match.group(1)] = (match.group(2), match.group(3))
        elif match := TEXT.match(line):
            texts[match.group(1)] = decode(match.group(2))

    def field(body, name):
        found = re.search(rf"\b{name}: (?:!(\d+)|\"([^\"]*)\"|(\d+))", body)
        return found and next(group for group in found.groups() if group is not None)

    def subprogram(scope):
        while scope in meta and meta[scope][0] != "DISubprogram":
            scope = field(meta[scope][1], "scope")
        return field(meta[scope][1], "name") if scope in meta else ""

    def written_at(location):
        while location in meta:
            body = meta[location][1]
            outer = field(body, "inlinedAt")
            if outer and subprogram(field(body, "scope")).startswith(GENERATED):
                location = outer
                continue
            return int(field(body, "line"))
        return 0

    groups = []
    current = None
    only_writes = True
    inside = False
    for line in lines:
        if line.startswith("define ") and "@main(" in line:
            inside = True
            continue
        if not inside:
            continue
        if line == "}":
            break
        if not line.strip() or line.rstrip().endswith(":"):
            continue
        match = WRITE.match(line)
        if not match:
            only_writes &= line.strip().startswith("ret ")
            continue
        kind, argument, location = match.groups()
        if kind == "newline":
            current = None
            continue
        value = constant(kind, argument, texts)
        if value is None:
            only_writes = False
            continue
        if current is None:
            current = {"line": written_at(location), "value": ""}
            groups.append(current)
        current["value"] += value
    return {"values": groups, "onlyConstants": only_writes}


def instruction_counts(stage):
    counts = {}
    function = None
    for entry in stage:
        text = entry["text"]
        if match := re.match(r'^define .*@("?[^"(]+(?:\([^)]*\))?"?)\(', text):
            function = match.group(1).strip('"')
            counts[function] = 0
        elif text == "}":
            function = None
        elif function and INSTRUCTION.match(text):
            counts[function] += 1
    return counts


def machine_counts(stage):
    counts = {}
    function = None
    for entry in stage:
        if match := re.match(r"^<(.*)>:$", entry["text"]):
            function = match.group(1)
            counts[function] = 0
        elif function and entry["text"].startswith("  "):
            counts[function] += 1
    return counts


class Recorder(Client):
    def request(self, method, params):
        result = super().request(method, params)
        if method == "initialize":
            self.capabilities = result["capabilities"]
        return result


def language_server(server, sources):
    client = Recorder(server, None)
    capabilities = client.capabilities
    result = {}
    try:
        for name, path in sources:
            uri = client.open(path)
            tokens = run_tokens(path)
            hovers = {}
            for line, column, text in tokens:
                if not re.match(r"^[A-Za-z_]\w*$", text):
                    continue
                answer = client.at("hover", uri, line, column)
                if answer:
                    hovers[f"{line}:{column}"] = {"length": len(text), "text": answer["contents"]["value"]}
            end = len(path.read_text().splitlines()) + 1
            span = {"start": {"line": 0, "character": 0}, "end": {"line": end, "character": 0}}
            hints = client.request("textDocument/inlayHint", {"textDocument": {"uri": uri}, "range": span}) or []
            lenses = client.request("textDocument/codeLens", {"textDocument": {"uri": uri}}) or []
            result[name] = {
                "hovers": hovers,
                "hints": [
                    {"line": hint["position"]["line"] + 1, "column": hint["position"]["character"] + 1, "label": label_text(hint["label"])}
                    for hint in hints
                ],
                "lenses": [
                    {"line": lens["range"]["start"]["line"] + 1, "title": lens["command"]["title"]} for lens in lenses if lens.get("command")
                ],
                "diagnostics": [
                    {
                        "line": item["range"]["start"]["line"] + 1,
                        "column": item["range"]["start"]["character"] + 1,
                        "severity": ("error", "warning", "information", "hint")[item.get("severity", 1) - 1],
                        "message": item["message"],
                    }
                    for item in client.diagnostics[uri]
                ],
            }
            client.close(uri)
        client.stop()
    finally:
        client.process.kill()
    return capabilities, result


def label_text(label):
    return label if isinstance(label, str) else "".join(part["value"] for part in label)


TOKENS = {}


def run_tokens(path):
    return TOKENS[path]


def read_tokens(stage):
    tokens = []
    for entry in stage:
        if match := re.match(r"^(\d+):(\d+) \w+ '(.*)'$", entry["text"]):
            tokens.append((int(match.group(1)), int(match.group(2)), match.group(3)))
    return tokens


def test_figures(server):
    programs = ROOT / "tests" / "programs"

    def count(kind, folders):
        return sum(1 for entry in (programs / kind).iterdir() if entry.is_dir() == folders and (folders or entry.suffix == ".tsl"))

    checks = run([sys.executable, str(ROOT / "tests" / "lsp.py"), server, str(ROOT / "tests")], cwd=ROOT).stdout
    passed, total = map(int, re.search(r"(\d+)/(\d+) passed", checks).groups())
    dialect = sum(len(re.findall(r"//\s*CHECK", path.read_text())) for path in (ROOT / "tests" / "dialect").glob("*.mlir"))
    return {
        "valid": count("valid", False),
        "validModules": count("valid", True),
        "invalid": count("invalid", False),
        "invalidModules": count("invalid", True),
        "serverCases": len([entry for entry in (ROOT / "tests" / "lsp").iterdir() if entry.is_dir() or entry.suffix == ".tsl"]),
        "serverPassed": passed,
        "serverTotal": total,
        "dialectChecks": dialect,
    }


def dialect_ops():
    text = (ROOT / "include" / "tesselate" / "Dialect" / "TslOps.td").read_text()
    return [
        {"name": "tsl." + name, "summary": summary}
        for name, summary in re.findall(r'def Tsl_\w+Op : Tsl_Op<"(\w+)".*?let summary = "([^"]*)"', text, re.S)
    ]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", type=Path, default=ROOT / "build" / "release")
    args = parser.parse_args()
    compiler = str((args.build / "tesselate").resolve())
    server = str((args.build / "tesselate-lsp").resolve())

    examples = []
    with tempfile.TemporaryDirectory() as scratch:
        for name, relative in EXAMPLES:
            source = ROOT / relative
            folder = Path(scratch) / name
            stages = {}
            for level in (0, 2):
                base = compile_stages(compiler, source, folder, level)
                if level == 0:
                    stages["tokens"] = positioned(base.with_suffix(".tokens").read_text().splitlines(), re.compile(r"^(\d+):"))
                    stages["ast"] = positioned(base.with_suffix(".ast").read_text().splitlines(), re.compile(r" @(\d+):\d+$"))
                    stages["symbols"] = positioned(base.with_suffix(".symbols").read_text().splitlines(), re.compile(r" @(\d+):\d+$"))
                    stages["mlir"] = mlir_stage(base.with_suffix(".mlir"))
                    stages["lowered"] = mlir_stage(base.with_suffix(".llvm.mlir"))
                    program = run([str(base.parent / "program")])
                else:
                    optimized = run([str(base.parent / "program")])
                    folded = folded_values(base.with_suffix(".ll"))
                stages[f"llvm{level}"] = llvm_stage(base.with_suffix(".ll"))
                stages[f"machine{level}"] = machine_stage(base.with_suffix(".o"))
            TOKENS[source] = read_tokens(stages["tokens"])
            examples.append(
                {
                    "id": name,
                    "path": relative,
                    "source": source.read_text().splitlines(),
                    "stages": stages,
                    "output": program.stdout,
                    "exit": program.returncode,
                    "sameOutput": optimized.stdout == program.stdout and optimized.returncode == program.returncode,
                    "folded": folded,
                    "irCounts": {str(level): instruction_counts(stages[f"llvm{level}"]) for level in (0, 2)},
                    "machineCounts": {str(level): machine_counts(stages[f"machine{level}"]) for level in (0, 2)},
                }
            )

    invalid = ROOT / INVALID
    TOKENS[invalid] = read_tokens(positioned(run([compiler, "--emit=tokens", invalid.name, "-o", "/dev/stdout"], cwd=invalid.parent).stdout.splitlines(), re.compile(r"^(\d+):")))
    compiled = run([compiler, invalid.name, "-o", "/dev/null"], cwd=invalid.parent)
    capabilities, editor = language_server(server, [(example["id"], ROOT / example["path"]) for example in examples] + [("invalid", invalid)])
    for example in examples:
        example["editor"] = editor[example["id"]]

    data = {
        "examples": examples,
        "invalid": {
            "path": INVALID,
            "source": invalid.read_text().splitlines(),
            "compiler": compiled.stderr.splitlines(),
            "exit": compiled.returncode,
            "editor": editor["invalid"],
            "tokens": [[line, column, len(text)] for line, column, text in TOKENS[invalid]],
        },
        "capabilities": sorted(key for key in capabilities if key.endswith("Provider") or key == "textDocumentSync"),
        "ops": dialect_ops(),
        "tests": test_figures(server),
        "made": {
            "commit": run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT).stdout.strip(),
            "llvm": run(["llvm-config", "--version"]).stdout.strip(),
            "target": platform.machine(),
            "date": datetime.date.today().isoformat(),
        },
    }
    (ROOT / "docs" / "data.js").write_text("const TESSELATE = " + json.dumps(data, separators=(",", ":")) + ";\n")


if __name__ == "__main__":
    main()
