"""Tests for loglog_plot.py. Run with: python3 -m unittest discover -s tools/docs"""

import tempfile
import unittest
from pathlib import Path
import xml.etree.ElementTree as ET

from loglog_plot import log_log_svg, main, read_series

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


class LogLogSvgLegend(unittest.TestCase):
    def test_names_each_series_in_order_with_its_colour_slot(self):
        series = [("potential", [1.0, 0.25]), ("field", [1.0, 0.5])]
        expected_names = ["potential", "field"]
        expected_strokes = ["#257de0", "#f47230"]  # categorical slots 1 and 2 (dataviz palette)

        svg_text = log_log_svg([2.0, 1.0], series)
        svg = ET.fromstring(svg_text)
        names = [text.text for text in svg.iter(SVG + "text") if text.get("data-legend")]
        strokes = [series_line(svg_text, name).get("stroke") for name in expected_names]

        self.assertEqual(names, expected_names)
        self.assertEqual(strokes, expected_strokes)


class LogLogSvgAxes(unittest.TestCase):
    def test_labels_every_decade_on_both_axes(self):
        x_values = [1.0, 10.0]
        series = [("potential", [1.0, 100.0])]
        expected = {"x": ["0", "1"], "y": ["0", "1", "2"]}

        svg = ET.fromstring(log_log_svg(x_values, series))

        for axis, decades in expected.items():
            labels = [text.get("data-decade") for text in svg.iter(SVG + "text")
                      if text.get("data-axis") == axis]
            self.assertEqual(labels, decades)

    def test_labels_the_data_x_values_when_x_spans_one_decade(self):
        # Box sizes 3 to 8 lie inside one decade, whose 10^0 and 10^1 labels alone can't be read.
        series = [("gap", [0.09, 0.04, 0.01, 0.005])]
        expected = ["3", "4", "6", "8"]

        svg = ET.fromstring(log_log_svg([3.0, 4.0, 6.0, 8.0], series))
        labels = [text.text for text in svg.iter(SVG + "text")
                  if text.get("data-axis") == "x-value"]

        self.assertEqual(labels, expected)

    def test_spans_a_whole_decade_when_every_value_is_one_power_of_ten(self):
        # The values 1.0 alone give the decade [10^0, 10^1], not an empty range.
        series = [("potential", [1.0, 1.0])]
        expected = ["0", "1"]

        svg = ET.fromstring(log_log_svg([1.0, 10.0], series))
        labels = [text.get("data-decade") for text in svg.iter(SVG + "text")
                  if text.get("data-axis") == "y"]

        self.assertEqual(labels, expected)

    def test_titles_each_axis(self):
        series = [("potential", [1.0, 0.25])]
        expected = {"x": "mean element size h (m)", "y": "relative error"}

        svg = ET.fromstring(
            log_log_svg([2.0, 1.0], series, x_label=expected["x"], y_label=expected["y"])
        )
        titles = {text.get("data-title"): text.text for text in svg.iter(SVG + "text")
                  if text.get("data-title")}

        self.assertEqual(titles, expected)


class LogLogSvgReferenceSlopes(unittest.TestCase):
    def test_draws_a_dashed_line_of_the_order_below_its_series_finest_point(self):
        # The order-2 line runs from half the series' value at its smallest x, (1, 0.5), to
        # (10, 50). With it, y spans the decades [0.1, 100]: 0.5 maps to 340 − 0.699/3 × 310
        # = 267.8 and 50 to 340 − 2.699/3 × 310 = 61.1.
        x_values = [1.0, 10.0]
        series = [("potential", [1.0, 100.0])]
        expected = {"x1": 80.0, "y1": 267.8, "x2": 480.0, "y2": 61.1}

        svg = ET.fromstring(log_log_svg(x_values, series, slopes=[2.0]))
        lines = [line for line in svg.iter(SVG + "line") if line.get("data-slope") == "2"]

        self.assertEqual(len(lines), 1)
        for attribute, value in expected.items():
            self.assertAlmostEqual(float(lines[0].get(attribute)), value, places=1)
        self.assertIsNotNone(lines[0].get("stroke-dasharray"))

    def test_starts_every_reference_line_below_the_lowest_series_so_none_hides_a_series(self):
        # At the smallest x (1), the lowest series is "capacitance" at 0.4: the order-2 line
        # starts at 0.2, not at half the potential's 0.8, which would lie on the capacitance.
        x_values = [1.0, 10.0]
        series = [("potential", [0.8, 80.0]), ("capacitance", [0.4, 40.0])]
        expected_start = (80.0, 308.9)  # y spans [0.1, 100]: 0.2 maps to 340 − 0.301/3 × 310

        svg = ET.fromstring(log_log_svg(x_values, series, slopes=[2.0]))
        line = next(line for line in svg.iter(SVG + "line") if line.get("data-slope") == "2")

        self.assertAlmostEqual(float(line.get("x1")), expected_start[0], places=1)
        self.assertAlmostEqual(float(line.get("y1")), expected_start[1], places=0)

    def test_names_each_reference_line_by_its_order(self):
        series = [("potential", [1.0, 0.25]), ("field", [1.0, 0.5])]
        expected = ["order 2", "order 1"]

        svg = ET.fromstring(
            log_log_svg([2.0, 1.0], series, slopes=[2.0, 1.0])
        )
        names = [text.text for text in svg.iter(SVG + "text") if text.get("data-slope")]

        self.assertEqual(names, expected)


class LogLogSvgRejectedInputs(unittest.TestCase):
    def test_rejects_a_series_with_a_value_that_is_not_positive_naming_it(self):
        for bad_value in (-0.5, 0.0):
            with self.subTest(bad_value=bad_value):
                series = [("potential", [1.0, 0.5]), ("gap", [1.0, bad_value])]

                with self.assertRaisesRegex(ValueError, "series gap: every value must be positive"):
                    log_log_svg([1.0, 2.0], series)

    def test_rejects_a_fifth_series_rather_than_reuse_a_colour(self):
        series = [(f"s{index}", [1.0, 0.5]) for index in range(5)]

        with self.assertRaisesRegex(ValueError, "at most 4 series, got 5"):
            log_log_svg([1.0, 2.0], series)


class CommandLine(unittest.TestCase):
    def test_plots_the_chosen_columns_of_a_table_file_into_an_svg_file(self):
        table = "# run 1\nh,potential,field,nodal\n2e-4,0.04,0.2,0.05\n1e-4,0.01,0.1,0.02\n"
        expected_series = ["potential", "field"]

        with tempfile.TemporaryDirectory() as directory:
            data, output = Path(directory, "study.csv"), Path(directory, "study.svg")
            data.write_text(table)
            main([str(data), str(output), "--x", "h", "--y", "potential,field",
                  "--slope", "2"])
            svg = ET.fromstring(output.read_text())

        drawn = [line.get("data-series") for line in svg.iter(SVG + "polyline")]
        self.assertEqual(drawn, expected_series)

    def test_rejects_a_column_the_table_lacks_naming_the_columns_it_has(self):
        with tempfile.TemporaryDirectory() as directory:
            data = Path(directory, "study.csv")
            data.write_text("h,potential\n2e-4,0.04\n1e-4,0.01\n")

            with self.assertRaisesRegex(ValueError, r"column fieldd is not in the table \(h, potential\)"):
                main([str(data), str(Path(directory, "out.svg")), "--x", "h", "--y", "fieldd"])


if __name__ == "__main__":
    unittest.main()
