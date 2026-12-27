"""Draws log-log convergence plots as SVG, using only the standard library (D-172).

Usage: python3 tools/docs/loglog_plot.py DATA.csv OUT.svg --x COLUMN --y COLUMN[,COLUMN...]
       [--slope ORDER:COLUMN ...] [--x-label TEXT] [--y-label TEXT]

DATA.csv has a header line of column names, then rows of numbers; lines starting with # are
comments (the run and commit the numbers came from).
"""

import math


def read_series(text):
    """Returns (columns, rows) from CSV text: a header line, then rows of numbers."""
    numbered = [(number, line.strip()) for number, line in enumerate(text.splitlines(), start=1)]
    numbered = [(number, line) for number, line in numbered if line and not line.startswith("#")]
    columns = [name.strip() for name in numbered[0][1].split(",")]
    rows = []
    for number, line in numbered[1:]:
        fields = line.split(",")
        if len(fields) != len(columns):
            raise ValueError(f"line {number}: {len(fields)} fields, expected {len(columns)}")
        rows.append([float(field) for field in fields])
    return columns, rows


WIDTH, HEIGHT = 640, 400
LEFT, RIGHT, TOP, BOTTOM = 80, 480, 30, 340  # the plot area, in SVG units


def decades(values):
    """The whole decades [low, high] of log10 that enclose `values`, at least one apart."""
    low = math.floor(min(math.log10(value) for value in values))
    high = math.ceil(max(math.log10(value) for value in values))
    return low, max(high, low + 1)


def log_log_svg(x_values, series, slopes=(), x_label="", y_label=""):
    """Returns an SVG document plotting each (name, values) series against x_values."""
    for name, values in [("x", x_values)] + list(series):
        if any(value <= 0 for value in values):
            raise ValueError(f"series {name}: every value must be positive on a log scale")
    x_low, x_high = decades(x_values)
    y_low, y_high = decades([value for _, values in series for value in values])

    def point(x, y):
        px = LEFT + (math.log10(x) - x_low) / (x_high - x_low) * (RIGHT - LEFT)
        py = BOTTOM - (math.log10(y) - y_low) / (y_high - y_low) * (BOTTOM - TOP)
        return round(px, 1), round(py, 1)

    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{HEIGHT}">']
    for name, values in series:
        points = " ".join("{},{}".format(*point(x, y)) for x, y in zip(x_values, values))
        parts.append(f'<polyline data-series="{name}" points="{points}" fill="none"/>')
    parts.append("</svg>")
    return "\n".join(parts)
