import argparse
import json
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

INSERTIONS = ("{", "}", "(", ")", ";", ".", ":", "->", "[", "]", "0", "x", "fn ", "class ", "let ", "import a;")


def truncate(source, rng):
    return source[:rng.randrange(len(source) + 1)]


def delete_spans(source, rng):
    for _ in range(rng.randint(1, 6)):
        start = rng.randrange(len(source) + 1)
        source = source[:start] + source[start + rng.randint(1, 8):]
    return source


def duplicate_line(source, rng):
    lines = source.split("\n")
    lines.insert(rng.randrange(len(lines) + 1), rng.choice(lines))
    return "\n".join(lines)


def insert_tokens(source, rng):
    for _ in range(rng.randint(1, 4)):
        position = rng.randrange(len(source) + 1)
        source = source[:position] + rng.choice(INSERTIONS) + source[position:]
    return source


MUTATIONS = (truncate, delete_spans, duplicate_line, insert_tokens)


def session(case, source, rng):
    uri = case.resolve().as_uri()
    lines = source.splitlines() or [""]
    document = {"textDocument": {"uri": uri}}
    messages = [
        {"id": 0, "method": "initialize", "params": {"rootUri": case.parent.resolve().as_uri(), "capabilities": {}}},
        {"method": "textDocument/didOpen", "params": {"textDocument": {**document["textDocument"], "text": source}}},
        {"id": 1, "method": "textDocument/documentSymbol", "params": document},
        {"id": 2, "method": "textDocument/semanticTokens/full", "params": document},
        {"id": 3, "method": "textDocument/codeLens", "params": document},
        {"id": 4, "method": "textDocument/foldingRange", "params": document},
        {"id": 5, "method": "workspace/symbol", "params": {"query": "a"}},
    ]
    whole = {"start": {"line": 0, "character": 0}, "end": {"line": len(lines), "character": 0}}
    messages.append({"id": 6, "method": "textDocument/inlayHint", "params": {**document, "range": whole}})
    methods = (
        "completion",
        "hover",
        "definition",
        "references",
        "rename",
        "prepareRename",
        "documentHighlight",
        "signatureHelp",
        "typeDefinition",
        "implementation",
        "prepareTypeHierarchy",
        "prepareCallHierarchy",
    )
    for index in range(10, 10 + 2 * len(methods)):
        line = rng.randrange(len(lines))
        position = {"line": line, "character": rng.randrange(len(lines[line]) + 1)}
        params = {**document, "position": position, "newName": "renamed", "context": {"includeDeclaration": True}}
        messages.append({"id": index, "method": f"textDocument/{methods[index % len(methods)]}", "params": params})
        other = rng.randrange(len(lines))
        end = {"line": other, "character": rng.randrange(len(lines[other]) + 1)}
        selection = {"start": min(position, end, key=lambda p: (p["line"], p["character"])), "end": max(position, end, key=lambda p: (p["line"], p["character"]))}
        context = {"diagnostics": []}
        messages.append({"id": 100 + index, "method": "textDocument/codeAction", "params": {**document, "range": selection, "context": context}})
    messages += [{"id": 99, "method": "shutdown"}, {"method": "exit"}]
    stream = ""
    for message in messages:
        body = json.dumps({"jsonrpc": "2.0", **message})
        stream += f"Content-Length: {len(body.encode())}\r\n\r\n{body}"
    return stream


def problem(command, accepted, environment, stdin=None):
    try:
        ran = subprocess.run(command, input=stdin, capture_output=True, text=True, timeout=20, env=environment)
    except subprocess.TimeoutExpired:
        return "timed out"
    if ran.returncode not in accepted or "Sanitizer" in ran.stderr or "runtime error" in ran.stderr:
        return "\n".join(filter(None, [f"exited with {ran.returncode}", ran.stderr.strip()[-600:]]))
    if "internal error" in ran.stderr:
        return ran.stderr.strip()
    if '"code":-32603' in ran.stdout:
        return ran.stdout[ran.stdout.index('"code":-32603') :][:300]
    return None


def main():
    parser = argparse.ArgumentParser(description="Run mutated test programs through the compiler and the language server.")
    parser.add_argument("binaries", type=Path)
    parser.add_argument("programs", type=Path)
    parser.add_argument("--count", type=int, default=500)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--failures", type=Path, default=Path("build/fuzz"))
    args = parser.parse_args()

    compiler = str((args.binaries / "tesselate").resolve())
    server = str((args.binaries / "tesselate-lsp").resolve())
    sources = [path.read_text() for path in sorted(args.programs.rglob("*.tsl"))]
    rng = random.Random(args.seed)
    environment = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
    failures = 0

    with tempfile.TemporaryDirectory() as directory:
        case = Path(directory) / "case.tsl"
        output = Path(directory) / "case.ll"
        for index in range(args.count):
            source = rng.choice(MUTATIONS)(rng.choice(sources), rng)
            case.write_text(source)
            checks = (
                ("tesselate", [compiler, "--emit=llvm", "-o", str(output), str(case)], (0, 84), None),
                ("tesselate-lsp", [server], (0,), session(case, source, rng)),
            )
            for name, command, accepted, stdin in checks:
                found = problem(command, accepted, environment, stdin)
                if found:
                    failures += 1
                    args.failures.mkdir(parents=True, exist_ok=True)
                    saved = args.failures / f"{args.seed}-{index}.tsl"
                    saved.write_text(source)
                    print(f"FAIL {name} on {saved}: {found}")
                    break

    print(f"{args.count - failures}/{args.count} variants passed (seed {args.seed})")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
