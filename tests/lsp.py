import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

HEADER = re.compile(r"Expected (\w+)(?: at (\d+):(\d+))?(?: (includes|excludes))?:")
HIGHLIGHT_KINDS = {1: "text", 2: "read", 3: "write"}
ORDERED = ("hover", "signature", "symbols", "fixes")


class Client:
    def __init__(self, server, root):
        self.process = subprocess.Popen([server], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.next_id = 0
        self.diagnostics = {}
        result = self.request(
            "initialize",
            {
                "rootUri": root.resolve().as_uri() if root else None,
                "capabilities": {"textDocument": {"completion": {"completionItem": {"snippetSupport": True}}}},
            },
        )
        self.token_types = result["capabilities"]["semanticTokensProvider"]["legend"]["tokenTypes"]
        self.notify("initialized", {})

    def send(self, message):
        body = json.dumps({"jsonrpc": "2.0", **message}).encode()
        self.process.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        self.process.stdin.flush()

    def receive(self):
        headers = {}
        while True:
            line = self.process.stdout.readline()
            if not line:
                raise RuntimeError(f"server exited with {self.process.wait()}")
            line = line.decode().strip()
            if not line:
                break
            key, value = line.split(":", 1)
            headers[key.lower()] = value.strip()
        message = json.loads(self.process.stdout.read(int(headers["content-length"])))
        if message.get("method") == "textDocument/publishDiagnostics":
            self.diagnostics[message["params"]["uri"]] = message["params"]["diagnostics"]
        return message

    def request(self, method, params):
        self.next_id += 1
        self.send({"id": self.next_id, "method": method, "params": params})
        while True:
            message = self.receive()
            if message.get("id") == self.next_id:
                if "error" in message:
                    raise RuntimeError(f"{method}: {message['error']['message']}")
                return message["result"]

    def notify(self, method, params):
        self.send({"method": method, "params": params})

    def open(self, path, text=None):
        uri = path.resolve().as_uri()
        self.diagnostics.pop(uri, None)
        document = {"uri": uri, "languageId": "tesselate", "version": 1, "text": text or path.read_text()}
        self.notify("textDocument/didOpen", {"textDocument": document})
        while uri not in self.diagnostics:
            self.receive()
        return uri

    def close(self, uri):
        self.notify("textDocument/didClose", {"textDocument": {"uri": uri}})

    def at(self, method, uri, line, column, **extra):
        position = {"line": line - 1, "character": column - 1}
        return self.request(f"textDocument/{method}", {"textDocument": {"uri": uri}, "position": position, **extra})

    def stop(self):
        self.request("shutdown", None)
        self.notify("exit", None)
        code = self.process.wait(timeout=10)
        if code != 0:
            raise RuntimeError(f"server exited with {code} after shutdown")


def header_blocks(path):
    blocks = []
    for line in path.read_text().splitlines():
        if not line.startswith("//"):
            break
        text = line[2:].strip()
        match = HEADER.fullmatch(text)
        if match:
            position = (int(match[2]), int(match[3])) if match[2] else None
            blocks.append({"section": match[1], "position": position, "mode": match[4], "lines": []})
        elif blocks and text:
            blocks[-1]["lines"].append(text)
    return blocks


def place(uri, start, root):
    path = Path(uri.removeprefix("file://")).relative_to(root.parent.resolve()).as_posix()
    return f"{path}:{start['line'] + 1}:{start['character'] + 1}"


def start_of(entry):
    return f"{entry['range']['start']['line'] + 1}:{entry['range']['start']['character'] + 1}"


def diagnostic_lines(diagnostics):
    severity = {1: "error", 2: "warning"}
    return sorted(f"{start_of(d)}: {severity[d['severity']]}: {d['message']}" for d in diagnostics)


def symbol_lines(symbols, owner=""):
    found = []
    for symbol in symbols:
        name = f"{owner}{symbol['name']}"
        found.append(f"{name} {symbol['range']['start']['line'] + 1}-{symbol['range']['end']['line'] + 1}")
        found += symbol_lines(symbol.get("children", []), f"{name}.")
    return found


def token_words(client, data):
    line = column = 0
    found = []
    for i in range(0, len(data), 5):
        column = data[i + 1] if data[i] else column + data[i + 1]
        line += data[i]
        found.append(f"{line + 1}:{column + 1} {client.token_types[data[i + 3]]}")
    return found


def expected_words(block):
    if block["section"] in ("tokens", "highlights"):
        return [word for line in block["lines"] for word in re.findall(r"\d+:\d+ \w+", line)]
    if block["section"] in ("completion", "references", "rename"):
        return [word for line in block["lines"] for word in line.split()]
    return block["lines"]


def actual(client, uri, root, block):
    section, position = block["section"], block["position"]
    document = {"textDocument": {"uri": uri}}
    if section == "diagnostics":
        return diagnostic_lines(client.diagnostics[uri])
    if section == "symbols":
        return symbol_lines(client.request("textDocument/documentSymbol", document))
    if section == "tokens":
        data = client.request("textDocument/semanticTokens/full", document)["data"]
        wanted = {word.split(" ")[0] for word in expected_words(block)}
        return [word for word in token_words(client, data) if word.split(" ")[0] in wanted]
    line, column = position
    if section == "completion":
        return [item["label"] for item in client.at("completion", uri, line, column)["items"]]
    if section == "hover":
        hover = client.at("hover", uri, line, column)
        if hover is None:
            return ["none"]
        return [text for text in hover["contents"]["value"].splitlines() if text and not text.startswith("```")]
    if section == "definition":
        found = client.at("definition", uri, line, column)
        return [place(found["uri"], found["range"]["start"], root)] if found else ["none"]
    if section == "references":
        found = client.at("references", uri, line, column, context={"includeDeclaration": True}) or []
        return [place(entry["uri"], entry["range"]["start"], root) for entry in found]
    if section == "rename":
        changes = client.at("rename", uri, line, column, newName="renamed")["changes"]
        return [place(file, edit["range"]["start"], root) for file, edits in changes.items() for edit in edits]
    if section == "highlights":
        found = client.at("documentHighlight", uri, line, column)
        return [f"{start_of(entry)} {HIGHLIGHT_KINDS[entry['kind']]}" for entry in found]
    if section == "signature":
        found = client.at("signatureHelp", uri, line, column)
        if found is None:
            return ["none"]
        return [f"{found['signatures'][found['activeSignature']]['label']} | parameter {found['activeParameter']}"]
    if section == "fixes":
        start = {"line": line - 1, "character": column - 1}
        diagnostics = [d for d in client.diagnostics[uri] if d["range"]["start"] == start]
        params = {**document, "range": {"start": start, "end": start}, "context": {"diagnostics": diagnostics}}
        return [action["title"] for action in client.request("textDocument/codeAction", params)]
    raise ValueError(f"unknown section '{section}'")


def compare(block, found):
    wanted = expected_words(block)
    if block["mode"] == "includes":
        return [f"  - {word}" for word in wanted if word not in found]
    if block["mode"] == "excludes":
        return [f"  + {word}" for word in wanted if word in found]
    same = found == wanted if block["section"] in ORDERED else sorted(found) == sorted(wanted)
    if same:
        return []
    lines = [f"  - {word}" for word in wanted if word not in found]
    lines += [f"  + {word}" for word in found if word not in wanted]
    return lines or [f"  expected {wanted}, got {found}"]


def check_case(server, root):
    blocks = header_blocks(root)
    if not any(block["section"] == "diagnostics" for block in blocks):
        blocks.insert(0, {"section": "diagnostics", "position": None, "mode": None, "lines": []})
    client = Client(server, root.parent)
    problems = []
    try:
        uri = client.open(root)
        for block in blocks:
            name = block["section"] + (" at {}:{}".format(*block["position"]) if block["position"] else "")
            try:
                differences = compare(block, actual(client, uri, root, block))
            except (RuntimeError, KeyError, TypeError) as error:
                differences = [f"  {error}"]
            if differences:
                problems.append(f"{name} differ:\n" + "\n".join(differences))
        client.stop()
    finally:
        client.process.kill()
    return "\n".join(problems) or None


def check_buffers(server, tests):
    folder = tests / "lsp" / "imports"
    client = Client(server, folder)
    try:
        shapes = folder / "geometry" / "shapes.tsl"
        edited = shapes.read_text().replace("    pub side: float;", "    pub side: float;\n    pub edge: float;")
        client.open(shapes, edited)
        main = folder / "main.tsl"
        uri = client.open(main)
        line = next(i for i, text in enumerate(main.read_text().splitlines(), 1) if "print(s." in text)
        column = main.read_text().splitlines()[line - 1].index("s.") + 3
        labels = [item["label"] for item in client.at("completion", uri, line, column)["items"]]
        client.stop()
    finally:
        client.process.kill()
    return None if "edge" in labels else f"completion ignores the open buffer: {labels}"


def compiler_positions(root, folder):
    positions = set()
    for line in root.read_text().splitlines()[1:]:
        if not line.startswith("//") or not line[2:].strip():
            break
        text = line[2:].strip()
        if folder:
            if not text.startswith("main.tsl:"):
                continue
            text = text[len("main.tsl:") :]
        match = re.match(r"(\d+:\d+): (error|warning)", text)
        if match:
            positions.add(f"{match[1]}: {match[2]}")
    return positions


def check_program(client, entry, invalid):
    root = entry / "main.tsl" if entry.is_dir() else entry
    uri = client.open(root)
    found = diagnostic_lines(client.diagnostics[uri])
    client.close(uri)
    if invalid:
        reported = {": ".join(line.split(": ")[:2]) for line in found}
        missing = sorted(compiler_positions(root, entry.is_dir()) - reported)
        return f"the server misses {missing}" if missing else None
    errors = [line for line in found if ": error: " in line]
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
    results.append(("lsp/open buffers", check_buffers(server, args.tests)))
    client = Client(server, None)
    try:
        for kind in ("valid", "invalid"):
            for entry in sorted((args.tests / "programs" / kind).iterdir()):
                if entry.is_dir() or entry.suffix == ".tsl":
                    results.append((f"programs/{kind}/{entry.name}", check_program(client, entry, kind == "invalid")))
        client.stop()
    finally:
        client.process.kill()

    failures = [(name, problem) for name, problem in results if problem]
    for name, problem in failures:
        print(f"FAIL {name}: {problem}")
    print(f"{len(results) - len(failures)}/{len(results)} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
