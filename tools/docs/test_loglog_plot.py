"""Tests for loglog_plot.py. Run with: python3 -m unittest discover -s tools/docs"""

import unittest
import xml.etree.ElementTree as ET

from loglog_plot import log_log_svg, read_series

SVG = "{http://www.w3.org/2000/svg}"


def series_line(svg_text, name):
    for line in ET.fromstring(svg_text).iter(SVG + "polyline"):
        if line.get("data-series") == name:
            return line
    return None


class ReadSeriesAcceptedInputs(unittest.TestCase):
    def test_reads_the_header_and_rows_skipping_comments(self):
        text = "# run 123 on abc\nh,potential\n# a note\n0.5,0.25\n0.25,0.0625\n"
        expected_columns = ["h", "potential"]
        expected_rows = [[0.5, 0.25], [0.25, 0.0625]]

        columns, rows = read_series(text)

        self.assertEqual(columns, expected_columns)
        self.assertEqual(rows, expected_rows)


class ReadSeriesRejectedInputs(unittest.TestCase):
    def test_rejects_a_row_with_the_wrong_number_of_fields_naming_its_line(self):
        text = "h,potential\n0.5,0.25\n0.25\n"

        with self.assertRaisesRegex(ValueError, "line 3: 1 fields, expected 2"):
            read_series(text)


class LogLogSvgSeries(unittest.TestCase):
    def test_maps_each_series_onto_decades_left_to_right_and_bottom_to_top(self):
        # x spans the decade [1, 10] and y the decades [1, 100]: the plot area runs from
        # (80, 340) at the bottom left to (480, 30) at the top right.
        x_values = [1.0, 10.0]
        series = [("potential", [1.0, 100.0])]
        expected_points = "80.0,340.0 480.0,30.0"

        line = series_line(log_log_svg(x_values, series), "potential")

        self.assertIsNotNone(line)
        self.assertEqual(line.get("points"), expected_points)


class LogLogSvgRejectedInputs(unittest.TestCase):
    def test_rejects_a_series_with_a_value_that_is_not_positive_naming_it(self):
        series = [("potential", [1.0, 0.5]), ("gap", [1.0, -0.5])]

        with self.assertRaisesRegex(ValueError, "series gap: every value must be positive"):
            log_log_svg([1.0, 2.0], series)


if __name__ == "__main__":
    unittest.main()
