"""Tests for loglog_plot.py. Run with: python3 -m unittest discover -s tools/docs"""

import unittest

from loglog_plot import read_series


class ReadSeriesAcceptedInputs(unittest.TestCase):
    def test_reads_the_header_and_rows_skipping_comments(self):
        text = "# run 123 on abc\nh,potential\n# a note\n0.5,0.25\n0.25,0.0625\n"
        expected_columns = ["h", "potential"]
        expected_rows = [[0.5, 0.25], [0.25, 0.0625]]

        columns, rows = read_series(text)

        self.assertEqual(columns, expected_columns)
        self.assertEqual(rows, expected_rows)


if __name__ == "__main__":
    unittest.main()
