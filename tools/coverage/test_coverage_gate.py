"""Tests for coverage_gate.py. Run with: python3 -m unittest discover -s tools/coverage"""

import unittest

from coverage_gate import (
    Exclusion,
    FileCoverage,
    Totals,
    apply_exclusions,
    badge,
    compute_totals,
    find_stale,
    parse_lcov,
    percentage,
    scan_markers,
    uncovered_locations,
)

TEST_PATH = "src/core/Example.cpp"
TEST_OTHER_PATH = "src/core/Other.cpp"


class ScanMarkersAcceptedInputs(unittest.TestCase):
    def test_line_marker_excludes_its_own_line(self):
        source = "int a;\nreturn x; // ETS_COVERAGE_EXCLUDE_LINE: unreachable\n"
        expected = [Exclusion(TEST_PATH, 2, 2, "unreachable")]

        scan = scan_markers(TEST_PATH, source)

        self.assertEqual(scan.exclusions, expected)
        self.assertEqual(scan.errors, [])

    def test_block_markers_exclude_start_to_stop_inclusive(self):
        source = (
            "int a;\n"
            "// ETS_COVERAGE_EXCLUDE_START: defensive check\n"
            "if (x) {\n"
            "}\n"
            "// ETS_COVERAGE_EXCLUDE_STOP\n"
            "int b;\n"
        )
        expected = [Exclusion(TEST_PATH, 2, 5, "defensive check")]

        scan = scan_markers(TEST_PATH, source)

        self.assertEqual(scan.exclusions, expected)
        self.assertEqual(scan.errors, [])

    def test_ignores_files_without_markers(self):
        scan = scan_markers(TEST_PATH, "int a;\nint b;\n")

        self.assertEqual(scan.exclusions, [])
        self.assertEqual(scan.errors, [])


class ScanMarkersRejectedInputs(unittest.TestCase):
    def test_reports_line_marker_without_reason(self):
        for description, source in (
            ("no colon", "x; // ETS_COVERAGE_EXCLUDE_LINE\n"),
            ("empty reason", "x; // ETS_COVERAGE_EXCLUDE_LINE:   \n"),
        ):
            with self.subTest(description):
                scan = scan_markers(TEST_PATH, source)

                self.assertEqual(scan.exclusions, [])
                self.assertEqual(
                    scan.errors,
                    [f"{TEST_PATH}:1: ETS_COVERAGE_EXCLUDE_LINE needs a reason after a colon"],
                )

    def test_reports_start_without_reason(self):
        source = "// ETS_COVERAGE_EXCLUDE_START\nx;\n// ETS_COVERAGE_EXCLUDE_STOP\n"

        scan = scan_markers(TEST_PATH, source)

        self.assertEqual(
            scan.errors,
            [
                f"{TEST_PATH}:1: ETS_COVERAGE_EXCLUDE_START needs a reason after a colon",
                f"{TEST_PATH}:3: ETS_COVERAGE_EXCLUDE_STOP without a matching "
                "ETS_COVERAGE_EXCLUDE_START",
            ],
        )

    def test_reports_stop_without_start(self):
        scan = scan_markers(TEST_PATH, "x;\n// ETS_COVERAGE_EXCLUDE_STOP\n")

        self.assertEqual(
            scan.errors,
            [
                f"{TEST_PATH}:2: ETS_COVERAGE_EXCLUDE_STOP without a matching "
                "ETS_COVERAGE_EXCLUDE_START"
            ],
        )

    def test_reports_start_without_stop(self):
        scan = scan_markers(TEST_PATH, "// ETS_COVERAGE_EXCLUDE_START: reason\nx;\n")

        self.assertEqual(scan.exclusions, [])
        self.assertEqual(
            scan.errors,
            [f"{TEST_PATH}:1: ETS_COVERAGE_EXCLUDE_START without a matching ETS_COVERAGE_EXCLUDE_STOP"],
        )

    def test_reports_nested_start(self):
        source = (
            "// ETS_COVERAGE_EXCLUDE_START: outer\n"
            "// ETS_COVERAGE_EXCLUDE_START: inner\n"
            "// ETS_COVERAGE_EXCLUDE_STOP\n"
        )
        expected_exclusions = [Exclusion(TEST_PATH, 1, 3, "outer")]

        scan = scan_markers(TEST_PATH, source)

        self.assertEqual(scan.exclusions, expected_exclusions)
        self.assertEqual(
            scan.errors,
            [f"{TEST_PATH}:2: ETS_COVERAGE_EXCLUDE_START inside another excluded block"],
        )


class ParseLcov(unittest.TestCase):
    def test_reads_lines_and_branches_per_file(self):
        tracefile = (
            "TN:\n"
            f"SF:{TEST_PATH}\n"
            "FN:3,example\n"
            "DA:3,2\n"
            "DA:4,0\n"
            "BRDA:3,0,0,1\n"
            "BRDA:3,0,1,0\n"
            "BRDA:5,0,0,-\n"
            "end_of_record\n"
            f"SF:{TEST_OTHER_PATH}\n"
            "DA:1,1\n"
            "end_of_record\n"
        )
        expected = {
            TEST_PATH: FileCoverage(lines={3: 2, 4: 0}, branches=[(3, 1), (3, 0), (5, 0)]),
            TEST_OTHER_PATH: FileCoverage(lines={1: 1}, branches=[]),
        }

        self.assertEqual(parse_lcov(tracefile), expected)

    def test_ignores_records_outside_a_file(self):
        self.assertEqual(parse_lcov("DA:1,1\nBRDA:1,0,0,1\n"), {})


class ApplyExclusions(unittest.TestCase):
    def test_removes_excluded_lines_and_branches_only_in_the_same_file(self):
        coverage = {
            TEST_PATH: FileCoverage(lines={1: 1, 2: 0, 3: 0}, branches=[(2, 0), (3, 1)]),
            TEST_OTHER_PATH: FileCoverage(lines={2: 0}, branches=[(2, 0)]),
        }
        exclusions = [Exclusion(TEST_PATH, 2, 2, "reason")]
        expected = {
            TEST_PATH: FileCoverage(lines={1: 1, 3: 0}, branches=[(3, 1)]),
            TEST_OTHER_PATH: FileCoverage(lines={2: 0}, branches=[(2, 0)]),
        }

        self.assertEqual(apply_exclusions(coverage, exclusions), expected)


class FindStale(unittest.TestCase):
    def test_keeps_exclusion_that_hides_an_uncovered_line(self):
        coverage = {TEST_PATH: FileCoverage(lines={4: 1, 5: 0}, branches=[])}

        self.assertEqual(find_stale(coverage, [Exclusion(TEST_PATH, 4, 5, "reason")]), [])

    def test_keeps_exclusion_that_hides_an_untaken_branch(self):
        coverage = {TEST_PATH: FileCoverage(lines={4: 3}, branches=[(4, 3), (4, 0)])}

        self.assertEqual(find_stale(coverage, [Exclusion(TEST_PATH, 4, 4, "reason")]), [])

    def test_reports_exclusion_whose_code_is_fully_covered(self):
        stale_exclusion = Exclusion(TEST_PATH, 4, 4, "reason")
        expected = [Exclusion(TEST_PATH, 4, 4, "reason")]
        coverage = {TEST_PATH: FileCoverage(lines={4: 2, 5: 0}, branches=[(4, 1), (4, 1), (5, 0)])}

        self.assertEqual(find_stale(coverage, [stale_exclusion]), expected)

    def test_reports_exclusion_in_a_file_without_coverage_data(self):
        stale_exclusion = Exclusion(TEST_OTHER_PATH, 1, 1, "reason")
        expected = [Exclusion(TEST_OTHER_PATH, 1, 1, "reason")]

        self.assertEqual(find_stale({}, [stale_exclusion]), expected)


class Totaling(unittest.TestCase):
    def test_counts_hits_and_totals_across_files(self):
        coverage = {
            TEST_PATH: FileCoverage(lines={1: 2, 2: 0}, branches=[(1, 1), (1, 0)]),
            TEST_OTHER_PATH: FileCoverage(lines={1: 1}, branches=[(1, 4)]),
        }
        expected = Totals(lines_hit=2, lines_total=3, branches_hit=2, branches_total=3)

        self.assertEqual(compute_totals(coverage), expected)

    def test_percentage_of_nothing_to_cover_is_full(self):
        for description, hit, total, expected in (
            ("nothing to cover", 0, 0, 100.0),
            ("half covered", 1, 2, 50.0),
            ("fully covered", 3, 3, 100.0),
        ):
            with self.subTest(description):
                self.assertEqual(percentage(hit, total), expected)

    def test_lists_uncovered_lines_and_branches_sorted(self):
        coverage = {
            TEST_PATH: FileCoverage(lines={3: 0, 1: 1}, branches=[(2, 0), (2, 1)]),
        }
        expected = [f"{TEST_PATH}:2 (branch)", f"{TEST_PATH}:3"]

        self.assertEqual(uncovered_locations(coverage), expected)


class Badge(unittest.TestCase):
    def test_full_coverage_is_green(self):
        totals = Totals(lines_hit=4, lines_total=4, branches_hit=0, branches_total=0)
        expected = {
            "schemaVersion": 1,
            "label": "coverage",
            "message": "lines 100% | branches 100%",
            "color": "brightgreen",
        }

        self.assertEqual(badge(totals), expected)

    def test_partial_coverage_is_red(self):
        for description, totals, expected_message in (
            ("lines short", Totals(1, 2, 1, 1), "lines 50% | branches 100%"),
            ("branches short", Totals(1, 1, 1, 4), "lines 100% | branches 25%"),
        ):
            with self.subTest(description):
                result = badge(totals)

                self.assertEqual(result["message"], expected_message)
                self.assertEqual(result["color"], "red")


if __name__ == "__main__":
    unittest.main()
