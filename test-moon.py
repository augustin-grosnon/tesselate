#!/usr/bin/env python3

from __future__ import annotations

import argparse
import dataclasses
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
from typing import Sequence


@dataclasses.dataclass(slots=True)
class ExpectedOutput:
    lines: list[str]
    asserted: bool
    stdin_text: str = ""
    reason: str = ""


@dataclasses.dataclass(slots=True)
class FeatureMatrix:
    rows: dict[str, bool]
    present: bool


@dataclasses.dataclass(slots=True)
class MoonExecution:
    returncode: int
    stdout: str
    stderr: str
    timed_out: bool


@dataclasses.dataclass(slots=True)
class ParsedMoonOutput:
    lines: list[str]
    cycles: int | None
    errors: list[str]


@dataclasses.dataclass(slots=True)
class TestCase:
    name: str
    moon_file: pathlib.Path
    src_file: pathlib.Path | None
    expected: ExpectedOutput
    matrix: FeatureMatrix


@dataclasses.dataclass(slots=True)
class TestResult:
    case: TestCase
    passed: bool
    parsed: ParsedMoonOutput
    execution: MoonExecution
    message: str


class ExpectedOutputParser:
    _MATRIX_ITEMS: tuple[str, ...] = (
        "1.1", "1.2", "1.3", "1.4",
        "2.1", "2.2", "2.3", "2.4",
        "3.1", "3.2", "3.3", "3.4",
        "4.1", "4.2", "4.3", "4.4",
        "5.1", "5.2", "5.3",
    )

    def __init__(self) -> None:
        self._matrix_re = re.compile(r"^\s*//\s*(\d\.\d):\s*\|\s*(X?)\s*\|\s*(X?)\s*\|\s*$", re.IGNORECASE)

    def parse(self, src_file: pathlib.Path | None) -> ExpectedOutput:
        if src_file is None or not src_file.exists():
            return ExpectedOutput(lines=[], asserted=False, stdin_text="", reason="source file not found")

        raw_lines = src_file.read_text(encoding="utf-8").splitlines()
        header_index = -1
        for i, line in enumerate(raw_lines):
            if line.strip() == "// Expected output:":
                header_index = i
                break

        if header_index < 0:
            return ExpectedOutput(lines=[], asserted=False, stdin_text="", reason="expected header missing")

        expected: list[str] = []
        for line in raw_lines[header_index + 1:]:
            stripped = line.strip()
            if not stripped:
                break
            if not stripped.startswith("//"):
                break
            content = stripped[2:].strip()
            lowered = content.lower()
            if lowered.startswith("input:") or lowered.startswith("assignment 5 coverage:"):
                break
            if not content:
                continue
            expected.append(content)

        if any("not asserted" in x.lower() for x in expected):
            return ExpectedOutput(lines=[], asserted=False, stdin_text=self._parse_input(raw_lines), reason="explicitly non-asserted")

        if len(expected) == 1 and expected[0].lower() == "(no output)":
            return ExpectedOutput(lines=[], asserted=True, stdin_text=self._parse_input(raw_lines))

        return ExpectedOutput(lines=expected, asserted=True, stdin_text=self._parse_input(raw_lines))

    def parse_matrix(self, src_file: pathlib.Path | None) -> FeatureMatrix:
        if src_file is None or not src_file.exists():
            return FeatureMatrix(rows={item: False for item in self._MATRIX_ITEMS}, present=False)

        rows = {item: False for item in self._MATRIX_ITEMS}
        present = False

        for line in src_file.read_text(encoding="utf-8").splitlines():
            match = self._matrix_re.match(line)
            if match is None:
                continue

            item = match.group(1)
            yes_col = match.group(2).strip().upper() == "X"
            no_col = match.group(3).strip().upper() == "X"
            if item in rows:
                rows[item] = yes_col and not no_col
                present = True

        return FeatureMatrix(rows=rows, present=present)

    def _parse_input(self, raw_lines: list[str]) -> str:
        input_index = -1
        for i, line in enumerate(raw_lines):
            if line.strip() == "// Input:":
                input_index = i
                break

        if input_index < 0:
            return ""

        parts: list[str] = []
        for line in raw_lines[input_index + 1:]:
            stripped = line.strip()
            if not stripped:
                break
            if not stripped.startswith("//"):
                break
            content = stripped[2:].strip()
            if not content:
                continue
            if content.lower() == "(none)":
                return ""
            parts.append(content)

        if not parts:
            return ""

        return "\n".join(parts) + "\n"


class MoonOutputParser:
    def __init__(self) -> None:
        self._cycles_re = re.compile(r"^\s*(\d+)\s+cycles\.?\s*$", re.IGNORECASE)

    def parse(self, stdout: str, stderr: str) -> ParsedMoonOutput:
        combined = []
        if stdout:
            combined.extend(stdout.splitlines())
        if stderr:
            combined.extend(stderr.splitlines())

        lines: list[str] = []
        errors: list[str] = []
        cycles: int | None = None

        for raw in combined:
            s = raw.strip()
            if not s:
                continue

            lower = s.lower()
            if lower.startswith("loading "):
                continue

            cycle_match = self._cycles_re.match(s)
            if cycle_match is not None:
                cycles = int(cycle_match.group(1))
                continue

            if "run-time error" in lower or "loader errors" in lower or "undefined symbol" in lower or "error at `" in lower:
                errors.append(s)
                continue

            lines.append(s)

        return ParsedMoonOutput(lines=lines, cycles=cycles, errors=errors)


class MoonRunner:
    def __init__(self, moon_binary: pathlib.Path, timeout_seconds: float) -> None:
        self._moon_binary = moon_binary
        self._timeout_seconds = timeout_seconds

    def run(self, moon_file: pathlib.Path, stdin_text: str) -> MoonExecution:
        try:
            with tempfile.TemporaryDirectory(prefix="moonrun_") as tmp_dir:
                tmp_moon = pathlib.Path(tmp_dir) / "test.moon"
                shutil.copy2(moon_file, tmp_moon)

                completed = subprocess.run(
                    [str(self._moon_binary), str(tmp_moon)],
                    check=False,
                    capture_output=True,
                    text=True,
                    input=stdin_text,
                    timeout=self._timeout_seconds,
                )
            return MoonExecution(
                returncode=completed.returncode,
                stdout=completed.stdout,
                stderr=completed.stderr,
                timed_out=False,
            )
        except subprocess.TimeoutExpired as exc:
            out = exc.stdout if isinstance(exc.stdout, str) else ""
            err = exc.stderr if isinstance(exc.stderr, str) else ""
            return MoonExecution(returncode=124, stdout=out, stderr=err, timed_out=True)


class MoonTestSuite:
    def __init__(
        self,
        moon_binary: pathlib.Path,
        output_dir: pathlib.Path,
        src_dir: pathlib.Path,
        timeout_seconds: float,
        strict_expected: bool,
    ) -> None:
        self._moon_binary = moon_binary
        self._output_dir = output_dir
        self._src_dir = src_dir
        self._strict_expected = strict_expected
        self._runner = MoonRunner(moon_binary, timeout_seconds)
        self._expected_parser = ExpectedOutputParser()
        self._moon_parser = MoonOutputParser()

    def discover(self, pattern: str) -> list[TestCase]:
        moon_files = sorted(self._output_dir.glob(pattern))
        cases: list[TestCase] = []
        for moon_file in moon_files:
            stem = moon_file.stem
            src_file = self._resolve_src_file(moon_file)
            expected = self._expected_parser.parse(src_file)
            matrix = self._expected_parser.parse_matrix(src_file)

            try:
                display_name = str(moon_file.relative_to(self._output_dir).with_suffix(""))
            except ValueError:
                display_name = stem

            cases.append(TestCase(name=display_name, moon_file=moon_file, src_file=src_file, expected=expected, matrix=matrix))
        return cases

    def _resolve_src_file(self, moon_file: pathlib.Path) -> pathlib.Path | None:
        stem = moon_file.stem

        candidates: list[pathlib.Path] = []
        try:
            rel = moon_file.relative_to(self._output_dir)
            rel_parent = rel.parent
            if rel_parent.name == stem:
                rel_parent = rel_parent.parent

            if str(rel_parent) and str(rel_parent) != ".":
                candidates.append(self._src_dir / rel_parent / f"{stem}.src")
        except ValueError:
            pass

        candidates.append(self._src_dir / f"{stem}.src")

        for candidate in candidates:
            if candidate.exists():
                return candidate
        return None

    def _is_codegen_assert_case(self, case: TestCase) -> bool:
        if case.src_file is None:
            return False
        return case.src_file.stem.startswith("codegen_")

    def run_case(self, case: TestCase) -> TestResult:
        execution = self._runner.run(case.moon_file, case.expected.stdin_text)
        parsed = self._moon_parser.parse(execution.stdout, execution.stderr)

        if execution.timed_out:
            return TestResult(case, False, parsed, execution, "timed out")

        if parsed.errors:
            return TestResult(case, False, parsed, execution, "moon reported errors")

        if self._strict_expected and self._is_codegen_assert_case(case) and not case.expected.asserted:
            return TestResult(case, False, parsed, execution, f"missing asserted expected output ({case.expected.reason})")

        if self._strict_expected and self._is_codegen_assert_case(case) and not case.matrix.present:
            return TestResult(case, False, parsed, execution, "missing Assignment 5 feature matrix")

        if case.expected.asserted:
            if parsed.lines != case.expected.lines:
                return TestResult(case, False, parsed, execution, "output mismatch")

        return TestResult(case, True, parsed, execution, "ok")


class ConsoleReporter:
    def __init__(self, verbose_passes: bool) -> None:
        self._verbose_passes = verbose_passes

    def print_plan(self, moon_binary: pathlib.Path, count: int) -> None:
        print(f"Moon binary: {moon_binary}")
        print(f"Discovered tests: {count}")
        print()

    def print_result(self, result: TestResult) -> None:
        status = "PASS" if result.passed else "FAIL"
        cycles = f" cycles={result.parsed.cycles}" if result.parsed.cycles is not None else ""
        if result.passed and not self._verbose_passes:
            print(f"[{status}] {result.case.name}{cycles}")
            return

        print(f"[{status}] {result.case.name}{cycles} :: {result.message}")
        if not result.passed:
            if result.case.expected.asserted:
                print(f"  expected: {result.case.expected.lines}")
            else:
                print(f"  expected: <not asserted> ({result.case.expected.reason})")
            print(f"  actual:   {result.parsed.lines}")
            if result.parsed.errors:
                print("  moon-errors:")
                for err in result.parsed.errors:
                    print(f"    - {err}")

    def print_summary(self, results: Sequence[TestResult]) -> None:
        passed = sum(1 for r in results if r.passed)
        failed = len(results) - passed
        print()
        print("Summary")
        print(f"  passed: {passed}")
        print(f"  failed: {failed}")

        matrix_items = (
            "1.1", "1.2", "1.3", "1.4",
            "2.1", "2.2", "2.3", "2.4",
            "3.1", "3.2", "3.3", "3.4",
            "4.1", "4.2", "4.3", "4.4",
            "5.1", "5.2", "5.3",
        )
        point_details = {
            "1.1": "Allocate memory for basic types (integer, float).",
            "1.2": "Allocate memory for arrays of basic types.",
            "1.3": "Allocate memory for objects.",
            "1.4": "Allocate memory for arrays of objects.",
            "2.1": "Branch to a function's code block, execute the code block, branch back to the calling function.",
            "2.2": "Pass parameters as local values to the function's code block.",
            "2.3": "Upon execution of a return statement, pass the return value back to the calling function.",
            "2.4": "Call to member functions that can use their object's data members.",
            "3.1": "Assignment statement: assignment of the resulting value of an expression to a variable, independently of what is the expression to the right of the assignment operator.",
            "3.2": "Conditional statement: implementation of a branching mechanism.",
            "3.3": "Loop statement: implementation of a branching mechanism.",
            "3.4": "Input/output statement: Moon machine keyboard input/console output.",
            "4.1": "For arrays of basic types (integer and float), access to an array's elements.",
            "4.2": "For arrays of objects, access to an array's element's data members.",
            "4.3": "For objects, access to members of basic types.",
            "4.4": "For objects, access to members of array or object types.",
            "5.1": "Computing the value of an entire complex expression.",
            "5.2": "Expression involving an array factor whose indexes are themselves expressions.",
            "5.3": "Expression involving an object factor referring to object members.",
        }
        aggregate = {item: False for item in matrix_items}
        covered_count = {item: 0 for item in matrix_items}
        for result in results:
            if not result.passed or result.case.src_file is None or not result.case.src_file.stem.startswith("codegen_"):
                continue
            for item in matrix_items:
                covered = result.case.matrix.rows.get(item, False)
                aggregate[item] = aggregate[item] or covered
                if covered:
                    covered_count[item] += 1

        print("\nAssignment 5 Coverage (from passing codegen_* tests)")
        for item in matrix_items:
            status = "YES" if aggregate[item] else "NO"
            print(f"  {item}: {status} ({covered_count[item]} tests) - {point_details[item]}")


def parse_args(argv: Sequence[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--moon", default="./Documents/moon/source/moon_fixed")
    parser.add_argument("--output-dir", default="./Test/Output/Codegen/Valid")
    parser.add_argument("--src-dir", default="./Test/Src/Valid")
    parser.add_argument("--pattern", default="**/*.moon")
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--fail-fast", action="store_true")
    parser.add_argument("--non-strict-expected", action="store_true")
    parser.add_argument("--verbose-passes", action="store_true")
    return parser.parse_args(argv)


def main(argv: Sequence[str]) -> int:
    args = parse_args(argv)
    moon_binary = pathlib.Path(args.moon)
    output_dir = pathlib.Path(args.output_dir)
    src_dir = pathlib.Path(args.src_dir)

    if not moon_binary.exists():
        print(f"error: moon binary not found at {moon_binary}", file=sys.stderr)
        return 2

    if not output_dir.exists():
        print(f"error: output dir not found at {output_dir}", file=sys.stderr)
        return 2

    if not src_dir.exists():
        print(f"error: src dir not found at {src_dir}", file=sys.stderr)
        return 2

    suite = MoonTestSuite(
        moon_binary=moon_binary,
        output_dir=output_dir,
        src_dir=src_dir,
        timeout_seconds=args.timeout,
        strict_expected=not args.non_strict_expected,
    )

    cases = suite.discover(args.pattern)
    reporter = ConsoleReporter(verbose_passes=args.verbose_passes)
    reporter.print_plan(moon_binary, len(cases))

    if not cases:
        print("No tests discovered.")
        return 1

    results: list[TestResult] = []
    for case in cases:
        result = suite.run_case(case)
        reporter.print_result(result)
        results.append(result)
        if args.fail_fast and not result.passed:
            break

    reporter.print_summary(results)

    failures = sum(1 for r in results if not r.passed)
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
