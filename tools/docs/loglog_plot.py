"""Draws log-log convergence plots as SVG, using only the standard library (D-172).

Usage: python3 tools/docs/loglog_plot.py DATA.csv OUT.svg --x COLUMN --y COLUMN[,COLUMN...]
       [--slope ORDER:COLUMN ...] [--x-label TEXT] [--y-label TEXT]

DATA.csv has a header line of column names, then rows of numbers; lines starting with # are
comments (the run and commit the numbers came from).
"""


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
