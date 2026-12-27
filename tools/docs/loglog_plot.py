"""Draws log-log convergence plots as SVG, using only the standard library (D-172).

Usage: python3 tools/docs/loglog_plot.py DATA.csv OUT.svg --x COLUMN --y COLUMN[,COLUMN...]
       [--slope=ORDER ...] [--x-label TEXT] [--y-label TEXT]

DATA.csv has a header line of column names, then rows of numbers; lines starting with # are
comments (the run and commit the numbers came from).
"""

import argparse
import math
import sys
from pathlib import Path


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


# The dataviz skill's validated categorical slots 1 to 4, in fixed order (light mode), and its
# text and grid inks. Four slots at most: a fifth series is never a generated colour.
SERIES_COLOURS = ["#257de0", "#f47230", "#00b894", "#f2a600"]
TEXT_PRIMARY, TEXT_SECONDARY, GRID, SURFACE = "#191919", "#666666", "#e5e5e5", "#ffffff"
STYLE = (
    f"<style>text {{ font-family: sans-serif; font-size: 13px; fill: {TEXT_PRIMARY}; }} "
    f".grid {{ stroke: {GRID}; stroke-width: 1; }} "
    f".reference {{ stroke: {TEXT_SECONDARY}; stroke-width: 1.5; }}</style>"
)

WIDTH, HEIGHT = 640, 400
LEFT, RIGHT, TOP, BOTTOM = 80, 480, 30, 340  # the plot area, in SVG units


def decades(values):
    """The whole decades [low, high] of log10 that enclose `values`, at least one apart."""
    low = math.floor(min(math.log10(value) for value in values))
    high = math.ceil(max(math.log10(value) for value in values))
    return low, max(high, low + 1)


def reference_line(x_values, series, order):
    """A line of slope `order` from half the lowest series' value at the smallest x, across x.

    Returns ((x_start, y_start), (x_end, y_end), order). Starting below every series at the
    finest point, where an observed order is read, the line never hides a series.
    """
    finest = min(range(len(x_values)), key=lambda index: x_values[index])
    x_start = x_values[finest]
    y_start = min(values[finest] for _, values in series) / 2.0
    x_end = max(x_values)
    return (x_start, y_start), (x_end, y_start * (x_end / x_start) ** order), order


def log_log_svg(x_values, series, slopes=(), x_label="", y_label=""):
    """Returns an SVG document plotting each (name, values) series against x_values."""
    if len(series) > len(SERIES_COLOURS):
        raise ValueError(f"at most {len(SERIES_COLOURS)} series, got {len(series)}")
    for name, values in [("x", x_values)] + list(series):
        if any(value <= 0 for value in values):
            raise ValueError(f"series {name}: every value must be positive on a log scale")
    references = [reference_line(x_values, series, order) for order in slopes]
    x_low, x_high = decades(x_values)
    y_low, y_high = decades(
        [value for _, values in series for value in values]
        + [y for (_, y_start), (_, y_end), _ in references for y in (y_start, y_end)]
    )

    def point(x, y):
        px = LEFT + (math.log10(x) - x_low) / (x_high - x_low) * (RIGHT - LEFT)
        py = BOTTOM - (math.log10(y) - y_low) / (y_high - y_low) * (BOTTOM - TOP)
        return round(px, 1), round(py, 1)

    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{HEIGHT}" '
        f'viewBox="0 0 {WIDTH} {HEIGHT}">',
        STYLE,
        f'<rect width="{WIDTH}" height="{HEIGHT}" fill="{SURFACE}"/>',
    ]
    for decade in range(x_low, x_high + 1):
        px = point(10.0**decade, 10.0**y_low)[0]
        parts.append(f'<line x1="{px}" y1="{TOP}" x2="{px}" y2="{BOTTOM}" class="grid"/>')
        parts.append(
            f'<text data-axis="x" data-decade="{decade}" x="{px}" y="{BOTTOM + 20}" '
            f'text-anchor="middle">10<tspan dy="-6" font-size="10">{decade}</tspan></text>'
        )
    if x_high - x_low == 1:  # one decade: its end labels alone don't place the data
        for x in x_values:
            px = point(x, 10.0**y_low)[0]
            parts.append(
                f'<text data-axis="x-value" x="{px}" y="{BOTTOM + 20}" text-anchor="middle" '
                f'fill="{TEXT_SECONDARY}">{x:g}</text>'
            )
    for decade in range(y_low, y_high + 1):
        py = point(10.0**x_low, 10.0**decade)[1]
        parts.append(f'<line x1="{LEFT}" y1="{py}" x2="{RIGHT}" y2="{py}" class="grid"/>')
        parts.append(
            f'<text data-axis="y" data-decade="{decade}" x="{LEFT - 8}" y="{py + 4}" '
            f'text-anchor="end">10<tspan dy="-6" font-size="10">{decade}</tspan></text>'
        )
    for index, (name, values) in enumerate(series):
        colour = SERIES_COLOURS[index]
        coordinates = [point(x, y) for x, y in zip(x_values, values)]
        points = " ".join(f"{px},{py}" for px, py in coordinates)
        parts.append(
            f'<polyline data-series="{name}" points="{points}" fill="none" stroke="{colour}" '
            'stroke-width="2" stroke-linejoin="round" stroke-linecap="round"/>'
        )
        for px, py in coordinates:
            parts.append(
                f'<circle cx="{px}" cy="{py}" r="4" fill="{colour}" stroke="{SURFACE}" '
                'stroke-width="2"/>'
            )
        legend_y = TOP + 10 + 22 * index
        parts.append(
            f'<line x1="{RIGHT + 24}" y1="{legend_y}" x2="{RIGHT + 48}" y2="{legend_y}" '
            f'stroke="{colour}" stroke-width="2"/>'
        )
        parts.append(f'<text data-legend="1" x="{RIGHT + 56}" y="{legend_y + 4}">{name}</text>')
    for start, end, order in references:
        (x1, y1), (x2, y2) = point(*start), point(*end)
        parts.append(
            f'<line data-slope="{order:g}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" '
            'class="reference" stroke-dasharray="6 4"/>'
        )
        parts.append(
            f'<text data-slope="{order:g}" x="{x2 + 6}" y="{y2 + 4}" fill="{TEXT_SECONDARY}" '
            f'font-size="11">order {order:g}</text>'
        )
    parts.append(
        f'<text data-title="x" x="{(LEFT + RIGHT) / 2}" y="{HEIGHT - 12}" '
        f'text-anchor="middle">{x_label}</text>'
    )
    parts.append(
        f'<text data-title="y" x="18" y="{(TOP + BOTTOM) / 2}" text-anchor="middle" '
        f'transform="rotate(-90 18 {(TOP + BOTTOM) / 2})">{y_label}</text>'
    )
    parts.append("</svg>")
    return "\n".join(parts)


def main(argv):
    """Runs the command line (see the module docstring)."""
    parser = argparse.ArgumentParser(description="Draw a log-log convergence plot as SVG.")
    parser.add_argument("data")
    parser.add_argument("output")
    parser.add_argument("--x", required=True)
    parser.add_argument("--y", required=True)
    parser.add_argument("--slope", action="append", default=[])
    parser.add_argument("--x-label", default="")
    parser.add_argument("--y-label", default="")
    arguments = parser.parse_args(argv)

    columns, rows = read_series(Path(arguments.data).read_text())

    def column(name):
        if name not in columns:
            raise ValueError(f"column {name} is not in the table ({', '.join(columns)})")
        return [row[columns.index(name)] for row in rows]

    series = [(name, column(name)) for name in arguments.y.split(",")]
    slopes = [float(order) for order in arguments.slope]
    svg = log_log_svg(column(arguments.x), series, slopes, arguments.x_label, arguments.y_label)
    Path(arguments.output).write_text(svg + "\n")


if __name__ == "__main__":
    main(sys.argv[1:])
