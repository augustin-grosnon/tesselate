import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

SECTIONS = ("diagnostics", "declarations", "imports", "references", "scopes")


def header_blocks(path):
    blocks = {}
    current = None
    for line in path.read_text().splitlines():
        if not line.startswith("//"):
            break
        text = line[2:].strip()
        match = re.fullmatch(r"Expected (\w+):", text)
        if match:
            current = blocks.setdefault(match[1], [])
        elif current is not None and text:
            current.append(text)
    return blocks


def analyze(server, root):
    with tempfile.TemporaryDirectory() as directory:
        buffer = Path(directory) / "buffer.tsl"
        shutil.copy(root, buffer)
        ran = subprocess.run(
            [server, str(buffer), "--path", str(root.resolve())], capture_output=True, text=True, timeout=30
        )
    if ran.returncode != 0:
        raise RuntimeError(f"server exited with {ran.returncode}: {ran.stderr.strip()}")
    return json.loads(ran.stdout)


def diagnostics(output):
    found = [(error["line"], error["column"], "error", error["message"]) for error in output["lexingErrors"]]
    found += [(error.get("line", 0), error.get("column", 0), "error", error["message"]) for error in output["syntaxErrors"]]
    found += [
        (error["line"], error["column"], "error" if error["severity"] == "error" else "warning", error["message"])
        for error in output["semanticErrors"]
    ]
    return sorted(set(found))


def declarations(output, root):
    def place(entry):
        file = Path(entry["file"]).relative_to(root.parent.resolve()).as_posix() if "file" in entry else root.name
        return f"{file}:{entry['line']}"

    found = [f"class {entry['name']} {place(entry)}" for entry in output["classes"]]
    found += [f"function {entry['name']} {place(entry)}" for entry in output["functions"]]
    return sorted(found)


def references(output, names):
    found = []
    for symbol in output["symbols"]:
        if symbol["name"] in names and "file" not in symbol:
            positions = " ".join(f"{ref['line']}:{ref['column']}" for ref in symbol["references"])
            found.append(f"{symbol['name']} {positions}".strip())
    for function in output["functions"]:
        if function["name"] in names and "file" not in function:
            found.append(function["name"])
    return sorted(found)


def imports(output, root):
    found = []
    for entry in output["imports"]:
        file = Path(entry["file"]).relative_to(root.parent.resolve()).as_posix() if "file" in entry else "missing"
        found.append(f"{entry['module']} {entry['line']}:{entry['column']} {file}")
    return sorted(found)


def scopes(output):
    return sorted(f"{scope['name']} {scope['startLine']}-{scope['endLine']}" for scope in output["scopes"] if scope["id"] != 0)


def check_case(server, root):
    expected = header_blocks(root)
    output = analyze(server, root)
    actual = {
        "diagnostics": [f"{line}:{column}: {severity}: {message}" for line, column, severity, message in diagnostics(output)],
        "declarations": declarations(output, root),
        "imports": imports(output, root),
        "references": references(output, {line.split()[0] for line in expected.get("references", [])}),
        "scopes": scopes(output),
    }
    problems = []
    for section in SECTIONS:
        if section not in expected and section != "diagnostics":
            continue
        wanted = sorted(expected.get(section, []))
        if actual[section] != wanted:
            missing = [line for line in wanted if line not in actual[section]]
            extra = [line for line in actual[section] if line not in wanted]
            problems.append(
                f"{section} differ:\n" + "\n".join([f"  - {line}" for line in missing] + [f"  + {line}" for line in extra])
            )
    return "\n".join(problems) or None


def compiler_positions(root, folder):
    lines = root.read_text().splitlines()
    positions = set()
    for line in lines[1:]:
        if not line.startswith("//") or not line[2:].strip():
            break
        text = line[2:].strip()
        if folder:
            if not text.startswith("main.tsl:"):
                continue
            text = text[len("main.tsl:"):]
        match = re.match(r"(\d+):(\d+): (error|warning)", text)
        if match:
            positions.add((int(match[1]), int(match[2]), match[3]))
    return positions


def check_program(server, entry, invalid):
    root = entry / "main.tsl" if entry.is_dir() else entry
    found = diagnostics(analyze(server, root))
    if invalid:
        missing = compiler_positions(root, entry.is_dir()) - {(line, column, severity) for line, column, severity, _ in found}
        return f"the server misses {sorted(missing)}" if missing else None
    errors = [f"{line}:{column}: {message}" for line, column, severity, message in found if severity == "error"]
    return "the server reports " + " | ".join(errors) if errors else None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("server")
    parser.add_argument("tests", type=Path)
    args = parser.parse_args()
    server = str(Path(args.server).resolve())

    results = []
    for entry in sorted((args.tests / "lsp").iterdir()):
        root = entry / "main.tsl" if entry.is_dir() else entry
        if root.suffix == ".tsl":
            results.append((f"lsp/{entry.name}", check_case(server, root)))
    for kind in ("valid", "invalid"):
        for entry in sorted((args.tests / "programs" / kind).iterdir()):
            if entry.is_dir() or entry.suffix == ".tsl":
                results.append((f"programs/{kind}/{entry.name}", check_program(server, entry, kind == "invalid")))

    failures = [(name, problem) for name, problem in results if problem]
    for name, problem in failures:
        print(f"FAIL {name}: {problem}")
    print(f"{len(results) - len(failures)}/{len(results)} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
