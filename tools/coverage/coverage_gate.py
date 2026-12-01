#!/usr/bin/env python3
"""Coverage gate for the CI `coverage` job (NFR-6.1, NFR-6.2, D-7).

Reads Clang source-based coverage through `llvm-cov export -format=lcov`, applies the
project's in-source exclusion markers, and fails unless line and branch coverage are
both 100%.

Markers (each needs a reason after the colon):

    // ETS_COVERAGE_EXCLUDE_LINE: <reason>      excludes the line it is on
    // ETS_COVERAGE_EXCLUDE_START: <reason>     excludes every line up to and including
    // ETS_COVERAGE_EXCLUDE_STOP                the matching STOP line

The gate also fails when a marker has no reason, when START and STOP don't pair up,
and when a marker is stale: everything it excludes is already covered by the tests.

Uses only the Python standard library.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

LINE_MARKER = "ETS_COVERAGE_EXCLUDE_LINE"
START_MARKER = "ETS_COVERAGE_EXCLUDE_START"
STOP_MARKER = "ETS_COVERAGE_EXCLUDE_STOP"

_MARKER_PATTERN = re.compile(
    r"(?P<kind>ETS_COVERAGE_EXCLUDE_(?:LINE|START|STOP))(?::[ \t]*(?P<reason>[^\n]*?))?[ \t]*$"
)


@dataclass(frozen=True)
class Exclusion:
    """One marker and the source lines it excludes (1-based, inclusive)."""

    path: str
    first_line: int
    last_line: int
    reason: str


@dataclass
class MarkerScan:
    """Exclusions found in one file, plus any marker errors."""

    exclusions: list[Exclusion] = field(default_factory=list)
    errors: list[str] = field(default_factory=list)


@dataclass
class FileCoverage:
    """Line hit counts and branch hit counts for one source file."""

    lines: dict[int, int] = field(default_factory=dict)
    branches: list[tuple[int, int]] = field(default_factory=list)


@dataclass(frozen=True)
class Totals:
    """Covered and total counts for lines and branches."""

    lines_hit: int
    lines_total: int
    branches_hit: int
    branches_total: int


def scan_markers(path: str, text: str) -> MarkerScan:
    """Finds exclusion markers in one source file."""
    scan = MarkerScan()
    open_start: tuple[int, str] | None = None
    for line_number, line in enumerate(text.splitlines(), start=1):
        match = _MARKER_PATTERN.search(line)
        if match is None:
            continue
        kind = match.group("kind")
        reason = (match.group("reason") or "").strip()
        location = f"{path}:{line_number}"
        if kind == STOP_MARKER:
            if open_start is None:
                scan.errors.append(f"{location}: {STOP_MARKER} without a matching {START_MARKER}")
                continue
            start_line, start_reason = open_start
            scan.exclusions.append(Exclusion(path, start_line, line_number, start_reason))
            open_start = None
            continue
        if not reason:
            scan.errors.append(f"{location}: {kind} needs a reason after a colon")
            continue
        if kind == LINE_MARKER:
            scan.exclusions.append(Exclusion(path, line_number, line_number, reason))
        elif open_start is not None:
            scan.errors.append(f"{location}: {START_MARKER} inside another excluded block")
        else:
            open_start = (line_number, reason)
    if open_start is not None:
        scan.errors.append(f"{path}:{open_start[0]}: {START_MARKER} without a matching {STOP_MARKER}")
    return scan


def parse_lcov(text: str) -> dict[str, FileCoverage]:
    """Parses line (DA) and branch (BRDA) records from an lcov tracefile."""
    coverage: dict[str, FileCoverage] = {}
    current: FileCoverage | None = None
    for raw_line in text.splitlines():
        record, _, value = raw_line.partition(":")
        if record == "SF":
            current = coverage.setdefault(value, FileCoverage())
        elif record == "DA" and current is not None:
            line_number, count = value.split(",")[:2]
            current.lines[int(line_number)] = int(count)
        elif record == "BRDA" and current is not None:
            line_number, _block, _branch, taken = value.split(",")
            current.branches.append((int(line_number), 0 if taken == "-" else int(taken)))
        elif record == "end_of_record":
            current = None
    return coverage


def _excluded_lines(exclusions: list[Exclusion]) -> set[int]:
    return {
        line
        for exclusion in exclusions
        for line in range(exclusion.first_line, exclusion.last_line + 1)
    }


def apply_exclusions(
    coverage: dict[str, FileCoverage], exclusions: list[Exclusion]
) -> dict[str, FileCoverage]:
    """Returns coverage without the lines and branches the exclusions cover."""
    filtered: dict[str, FileCoverage] = {}
    for path, file_coverage in coverage.items():
        excluded = _excluded_lines([e for e in exclusions if e.path == path])
        filtered[path] = FileCoverage(
            lines={line: count for line, count in file_coverage.lines.items() if line not in excluded},
            branches=[branch for branch in file_coverage.branches if branch[0] not in excluded],
        )
    return filtered


def find_stale(coverage: dict[str, FileCoverage], exclusions: list[Exclusion]) -> list[Exclusion]:
    """Returns exclusions that hide nothing uncovered, so are not needed."""
    stale: list[Exclusion] = []
    for exclusion in exclusions:
        file_coverage = coverage.get(exclusion.path, FileCoverage())
        excluded = range(exclusion.first_line, exclusion.last_line + 1)
        hides_uncovered_line = any(file_coverage.lines.get(line) == 0 for line in excluded)
        hides_uncovered_branch = any(
            line in excluded and taken == 0 for line, taken in file_coverage.branches
        )
        if not hides_uncovered_line and not hides_uncovered_branch:
            stale.append(exclusion)
    return stale


def compute_totals(coverage: dict[str, FileCoverage]) -> Totals:
    """Adds up covered and total lines and branches across all files."""
    files = coverage.values()
    return Totals(
        lines_hit=sum(1 for f in files for count in f.lines.values() if count > 0),
        lines_total=sum(len(f.lines) for f in files),
        branches_hit=sum(1 for f in files for _, taken in f.branches if taken > 0),
        branches_total=sum(len(f.branches) for f in files),
    )


def percentage(hit: int, total: int) -> float:
    """Returns the covered percentage; nothing to cover counts as 100%."""
    return 100.0 if total == 0 else 100.0 * hit / total


def uncovered_locations(coverage: dict[str, FileCoverage]) -> list[str]:
    """Lists uncovered lines and branches as `path:line` strings, sorted."""
    locations = set()
    for path, file_coverage in coverage.items():
        locations.update(f"{path}:{line}" for line, count in file_coverage.lines.items() if count == 0)
        locations.update(
            f"{path}:{line} (branch)" for line, taken in file_coverage.branches if taken == 0
        )
    return sorted(locations)


def badge(totals: Totals) -> dict[str, object]:
    """Builds a shields.io endpoint badge description (D-49)."""
    lines = percentage(totals.lines_hit, totals.lines_total)
    branches = percentage(totals.branches_hit, totals.branches_total)
    return {
        "schemaVersion": 1,
        "label": "coverage",
        "message": f"lines {lines:.0f}% | branches {branches:.0f}%",
        "color": "brightgreen" if lines == 100.0 and branches == 100.0 else "red",
    }


def _export_lcov(llvm_cov: str, profdata: str, binaries: list[str], ignore_regex: str) -> str:
    command = [llvm_cov, "export", "-format=lcov", f"-instr-profile={profdata}", binaries[0]]
    command += [f"-object={binary}" for binary in binaries[1:]]
    command.append(f"-ignore-filename-regex={ignore_regex}")
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def _relative(coverage: dict[str, FileCoverage], root: Path) -> dict[str, FileCoverage]:
    result: dict[str, FileCoverage] = {}
    for path, file_coverage in coverage.items():
        absolute = Path(path)
        key = absolute.relative_to(root).as_posix() if absolute.is_relative_to(root) else path
        result[key] = file_coverage
    return result


def run(arguments: argparse.Namespace) -> int:
    """Runs the gate and returns the process exit code."""
    root = Path(arguments.source_root).resolve()
    raw = _relative(
        parse_lcov(
            _export_lcov(arguments.llvm_cov, arguments.profdata, arguments.binaries, arguments.ignore)
        ),
        root,
    )

    errors: list[str] = []
    exclusions: list[Exclusion] = []
    for path in sorted(raw):
        scan = scan_markers(path, (root / path).read_text(encoding="utf-8"))
        errors += scan.errors
        exclusions += scan.exclusions

    errors += [
        f"{e.path}:{e.first_line}: stale exclusion, the tests already cover it ({e.reason})"
        for e in find_stale(raw, exclusions)
    ]

    gated = apply_exclusions(raw, exclusions)
    totals = compute_totals(gated)
    line_percent = percentage(totals.lines_hit, totals.lines_total)
    branch_percent = percentage(totals.branches_hit, totals.branches_total)

    print(f"Lines:    {totals.lines_hit}/{totals.lines_total} ({line_percent:.2f}%)")
    print(f"Branches: {totals.branches_hit}/{totals.branches_total} ({branch_percent:.2f}%)")
    print(f"Exclusions: {len(exclusions)}")
    for exclusion in exclusions:
        print(f"  {exclusion.path}:{exclusion.first_line}-{exclusion.last_line}: {exclusion.reason}")

    if line_percent < 100.0 or branch_percent < 100.0:
        errors.append("coverage is below 100%; uncovered:")
        errors += [f"  {location}" for location in uncovered_locations(gated)]

    if arguments.badge_json:
        Path(arguments.badge_json).write_text(json.dumps(badge(totals)) + "\n", encoding="utf-8")

    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    return 1 if errors else 0


def main(argv: list[str] | None = None) -> int:
    """Parses command-line arguments and runs the gate."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--profdata", required=True, help="merged .profdata file")
    parser.add_argument("--source-root", required=True, help="repository root")
    parser.add_argument("--llvm-cov", default="llvm-cov", help="llvm-cov executable")
    parser.add_argument(
        "--ignore",
        default=r"(^|/)(tests|build|_deps)/",
        help="regex of file paths to leave out of coverage",
    )
    parser.add_argument("--badge-json", help="write a shields.io endpoint badge here")
    parser.add_argument("binaries", nargs="+", help="instrumented executables that were run")
    return run(parser.parse_args(argv))


if __name__ == "__main__":
    sys.exit(main())
