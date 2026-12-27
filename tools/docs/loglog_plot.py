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


def reference_line(x_values, values, order):
    """A line of slope `order` from half the series' value at its smallest x, across its x range.

    Returns ((x_start, y_start), (x_end, y_end), order), so the line sits just below the
    series' finest point, where an observed order is read.
    """
    finest = min(range(len(x_values)), key=lambda index: x_values[index])
    x_start, y_start = x_values[finest], values[finest] / 2.0
    x_end = max(x_values)
    return (x_start, y_start), (x_end, y_start * (x_end / x_start) ** order), order


def log_log_svg(x_values, series, slopes=(), x_label="", y_label=""):
    """Returns an SVG document plotting each (name, values) series against x_values."""
    for name, values in [("x", x_values)] + list(series):
        if any(value <= 0 for value in values):
            raise ValueError(f"series {name}: every value must be positive on a log scale")
    references = [reference_line(x_values, dict(series)[name], order) for order, name in slopes]
    x_low, x_high = decades(x_values)
    y_low, y_high = decades(
        [value for _, values in series for value in values]
        + [y for (_, y_start), (_, y_end), _ in references for y in (y_start, y_end)]
    )

    def point(x, y):
        px = LEFT + (math.log10(x) - x_low) / (x_high - x_low) * (RIGHT - LEFT)
        py = BOTTOM - (math.log10(y) - y_low) / (y_high - y_low) * (BOTTOM - TOP)
        return round(px, 1), round(py, 1)

    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{HEIGHT}">']
    for decade in range(x_low, x_high + 1):
        px = point(10.0**decade, 10.0**y_low)[0]
        parts.append(f'<line x1="{px}" y1="{TOP}" x2="{px}" y2="{BOTTOM}" class="grid"/>')
        parts.append(
            f'<text data-axis="x" data-decade="{decade}" x="{px}" y="{BOTTOM + 20}" '
            f'text-anchor="middle">10<tspan dy="-6" font-size="10">{decade}</tspan></text>'
        )
    for decade in range(y_low, y_high + 1):
        py = point(10.0**x_low, 10.0**decade)[1]
        parts.append(f'<line x1="{LEFT}" y1="{py}" x2="{RIGHT}" y2="{py}" class="grid"/>')
        parts.append(
            f'<text data-axis="y" data-decade="{decade}" x="{LEFT - 8}" y="{py + 4}" '
            f'text-anchor="end">10<tspan dy="-6" font-size="10">{decade}</tspan></text>'
        )
    for name, values in series:
        points = " ".join("{},{}".format(*point(x, y)) for x, y in zip(x_values, values))
        parts.append(f'<polyline data-series="{name}" points="{points}" fill="none"/>')
    for start, end, order in references:
        (x1, y1), (x2, y2) = point(*start), point(*end)
        parts.append(
            f'<line data-slope="{order:g}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" '
            'stroke-dasharray="6 4"/>'
        )
    parts.append("</svg>")
    return "\n".join(parts)
