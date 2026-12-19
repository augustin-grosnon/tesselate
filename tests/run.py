import argparse
import subprocess
import sys
import tempfile
from pathlib import Path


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


def run_valid(compiler, source, workdir):
    lines = source.read_text().splitlines()
    expected = header_block(lines, "Expected output")
    stdin = "\n".join(header_block(lines, "Input") or []) + "\n"
    executable = workdir / source.stem
    compiled = subprocess.run([compiler, "-w", "-o", str(executable), str(source)], capture_output=True, text=True)
    if compiled.returncode != 0:
        return f"does not compile:\n{compiled.stderr.strip()}"
    if expected is None:
        return None
    try:
        ran = subprocess.run([str(executable)], input=stdin, capture_output=True, text=True, timeout=10)
    except subprocess.TimeoutExpired:
        return "timed out"
    actual = ran.stdout.strip().splitlines()
    if actual != expected:
        return "output differs:\n  expected: " + " | ".join(expected) + "\n  actual:   " + " | ".join(actual)
    return None


def run_invalid(compiler, source, workdir):
    expected = header_block(source.read_text().splitlines(), "Expected errors") or []
    compiled = subprocess.run([compiler, "-Wall", "-o", str(workdir / source.stem), str(source)], capture_output=True, text=True)
    if compiled.returncode != 84:
        return f"compiler exited with {compiled.returncode}, expected 84"
    prefix = f"{source}:"
    actual = [line[len(prefix):].strip() for line in compiled.stderr.splitlines() if line.startswith(prefix)]
    if actual != expected:
        missing = [line for line in expected if line not in actual]
        extra = [line for line in actual if line not in expected]
        return "diagnostics differ:\n" + "\n".join([f"  - {line}" for line in missing] + [f"  + {line}" for line in extra])
    return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler")
    parser.add_argument("programs", type=Path)
    args = parser.parse_args()

    failures = 0
    total = 0
    with tempfile.TemporaryDirectory() as directory:
        workdir = Path(directory)
        for source in sorted(args.programs.glob("*/*.tsl")):
            total += 1
            invalid = source.parent.name.lower() == "invalid"
            problem = (run_invalid if invalid else run_valid)(args.compiler, source, workdir)
            if problem:
                failures += 1
                print(f"FAIL {source.parent.name}/{source.name}: {problem}")
    print(f"{total - failures}/{total} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
