"""Draws log-log convergence plots as SVG, using only the standard library (D-172).

Usage: python3 tools/docs/loglog_plot.py DATA.csv OUT.svg --x COLUMN --y COLUMN[,COLUMN...]
       [--slope ORDER:COLUMN ...] [--x-label TEXT] [--y-label TEXT]

DATA.csv has a header line of column names, then rows of numbers; lines starting with # are
comments (the run and commit the numbers came from).
"""


def read_series(text):
    """Returns (columns, rows) from CSV text: a header line, then rows of numbers."""
    lines = [line.strip() for line in text.splitlines()]
    lines = [line for line in lines if line and not line.startswith("#")]
    columns = [name.strip() for name in lines[0].split(",")]
    rows = [[float(field) for field in line.split(",")] for line in lines[1:]]
    return columns, rows
