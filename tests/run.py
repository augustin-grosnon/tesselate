import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

STAGES = (".tokens", ".ast", ".dot", ".symbols", ".mlir", ".llvm.mlir", ".ll", ".o")


def header_block(lines, title):
    stripped = [line.strip() for line in lines]
    if f"// {title}:" not in stripped:
        return None
    block = []
    for line in stripped[stripped.index(f"// {title}:") + 1:]:
        if not line.startswith("//") or not line[2:].strip() or line.endswith(("output:", "Input:", "errors:")):
            break
        block.append(line[2:].strip())
    return block


def compile_program(compiler, arguments, cwd):
    return subprocess.run([compiler, *arguments], capture_output=True, text=True, cwd=cwd)


def run_program(executable, lines, expected):
    stdin = "\n".join(header_block(lines, "Input") or []) + "\n"
    try:
        ran = subprocess.run([str(executable)], input=stdin, capture_output=True, text=True, timeout=10)
    except subprocess.TimeoutExpired:
        return "timed out"
    actual = ran.stdout.strip().splitlines()
    if actual != expected:
        return "output differs:\n  expected: " + " | ".join(expected) + "\n  actual:   " + " | ".join(actual)
    return None


def compare_errors(compiled, expected, normalize):
    if compiled.returncode != 84:
        return f"compiler exited with {compiled.returncode}, expected 84"
    actual = [line for line in (normalize(line) for line in compiled.stderr.splitlines()) if line]
    if actual != expected:
        missing = [line for line in expected if line not in actual]
        extra = [line for line in actual if line not in expected]
        return "diagnostics differ:\n" + "\n".join([f"  - {line}" for line in missing] + [f"  + {line}" for line in extra])
    return None


def run_file(compiler, source, workdir, invalid):
    lines = source.read_text().splitlines()
    executable = workdir / source.stem
    if invalid:
        expected = header_block(lines, "Expected errors") or []
        compiled = compile_program(compiler, ["-Wall", "-o", str(executable), str(source)], None)
        prefix = f"{source}:"

        def normalize(line):
            if line.startswith(prefix):
                return line[len(prefix):].strip()
            return line.strip() if line.startswith("tesselate:") else ""

        return compare_errors(compiled, expected, normalize)
    compiled = compile_program(compiler, ["-w", "--emit=all", "-o", str(executable), str(source)], None)
    if compiled.returncode != 0:
        return f"does not compile:\n{compiled.stderr.strip()}"
    outputs = {stage: executable.with_name(executable.name + stage) for stage in STAGES}
    missing = [stage for stage, path in outputs.items() if not path.is_file() or not path.stat().st_size]
    if missing:
        return "--emit=all wrote no " + ", ".join(missing)
    expected = header_block(lines, "Expected output")
    return None if expected is None else run_program(executable, lines, expected)


def run_directory(compiler, directory, workdir, invalid):
    lines = (directory / "main.tsl").read_text().splitlines()
    inputs = ["main.tsl"] + sorted(path.name for path in directory.glob("*.tsl") if path.name != "main.tsl")
    executable = workdir / directory.name
    if invalid:
        expected = header_block(lines, "Expected errors") or []
        compiled = compile_program(compiler, ["-Wall", "-o", str(executable), *inputs], directory)
        root = f"{directory.resolve()}/"
        return compare_errors(compiled, expected, lambda line: line.replace(root, "").strip())

    compiled = compile_program(compiler, ["-w", "-o", str(executable), *inputs], directory)
    if compiled.returncode != 0:
        return f"does not compile:\n{compiled.stderr.strip()}"
    expected = header_block(lines, "Expected output")
    problem = run_program(executable, lines, expected)
    if problem:
        return problem

    modules = []
    for source in sorted(directory.rglob("*.tsl")):
        name = "_".join(source.relative_to(directory).with_suffix("").parts)
        module = workdir / f"{directory.name}.{name}.tslo"
        relative = str(source.relative_to(directory))
        compiled = compile_program(compiler, ["-c", "-w", "-o", str(module), relative], directory)
        if compiled.returncode != 0:
            return f"does not compile with -c:\n{compiled.stderr.strip()}"
        modules.append(str(module))
    linked = compile_program(compiler, ["-o", str(executable), *modules], directory)
    if linked.returncode != 0:
        return f"compiled modules do not link:\n{linked.stderr.strip()}"
    problem = run_program(executable, lines, expected)
    return f"from compiled modules, {problem}" if problem else None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler")
    parser.add_argument("programs", type=Path)
    args = parser.parse_args()
    compiler = str(Path(args.compiler).resolve())

    failures = 0
    total = 0
    with tempfile.TemporaryDirectory() as directory:
        workdir = Path(directory)
        for kind in ("valid", "invalid"):
            invalid = kind == "invalid"
            for entry in sorted((args.programs / kind).iterdir()):
                if entry.is_dir():
                    problem = run_directory(compiler, entry, workdir, invalid)
                elif entry.suffix == ".tsl":
                    problem = run_file(compiler, entry, workdir, invalid)
                else:
                    continue
                total += 1
                if problem:
                    failures += 1
                    print(f"FAIL {kind}/{entry.name}: {problem}")
    print(f"{total - failures}/{total} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
