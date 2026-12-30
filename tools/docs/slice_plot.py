"""Draws a plane slice of an electrostatic solution as SVG, using only the standard library.

Reads an ASCII .vtu written by ets::writeVtu, cuts every tetrahedron at a plane z = constant,
and draws the scalar point field (the potential) as filled colour, with equipotential lines and
arrows along the vector cell field (E) projected onto the plane (D-173).

Usage: python3 tools/docs/slice_plot.py IN.vtu OUT.svg --window=XMIN,XMAX,YMIN,YMAX
       --scale=LOW,HIGH,LABEL [--scalar NAME] [--vector NAME] [--z Z] [--levels=V,V,...]
       [--arrow-spacing D] [--disc=X,Y,R,LABEL ...] [--title TEXT] [--tick D]
       [--raster-scale PIXELS_PER_PX] [--key=contour|arrow,TEXT ...]

Lengths are in m, as in the file; the axes are labelled in mm. Arrows are three quarters of their
spacing long. The potential is drawn as an image of --raster-scale pixels for each px of the
drawing (default 3).
"""

import argparse
import base64
import math
import struct
import sys
import xml.etree.ElementTree as ET
import zlib
from collections import defaultdict, namedtuple
from pathlib import Path

Grid = namedtuple("Grid", "points tetrahedra point_data cell_data")


def _tuples(array):
    """The values of a DataArray, grouped into tuples of its NumberOfComponents."""
    if array.get("format") != "ascii":
        name = array.get("Name", "Points")
        raise ValueError(f'{name}: format "{array.get("format")}", expected "ascii"')
    components = int(array.get("NumberOfComponents", "1"))
    values = [float(value) for value in array.text.split()]
    return [tuple(values[i:i + components]) for i in range(0, len(values), components)]


def read_vtu(text):
    """Returns the Grid of an ASCII .vtu file's text: points (x, y, z), tetrahedra (four point
    indices each), and the point and cell fields by name, each a list of tuples."""
    piece = ET.fromstring(text).find("UnstructuredGrid/Piece")
    points = _tuples(piece.find("Points/DataArray"))
    cells = {array.get("Name"): array for array in piece.find("Cells")}
    connectivity = [int(value[0]) for value in _tuples(cells["connectivity"])]
    tetrahedra = [tuple(connectivity[i:i + 4]) for i in range(0, len(connectivity), 4)]
    point_data = {array.get("Name"): _tuples(array) for array in piece.find("PointData")}
    cell_data = {array.get("Name"): _tuples(array) for array in piece.find("CellData")}
    return Grid(points, tetrahedra, point_data, cell_data)


def cut_tetrahedron(corners, values, z):
    """The polygon where the plane at height z cuts a tetrahedron, as a list of ((x, y), value)
    corners, with the value interpolated linearly along the tetrahedron's edges. A corner at
    height z counts as above the plane, so a plane that only touches the tetrahedron cuts
    nothing."""
    above = [corner[2] >= z for corner in corners]
    polygon = []
    for first in range(4):
        for second in range(first + 1, 4):
            if above[first] != above[second]:
                (x1, y1, z1), (x2, y2, z2) = corners[first], corners[second]
                fraction = (z - z1) / (z2 - z1)
                point = (x1 + fraction * (x2 - x1), y1 + fraction * (y2 - y1))
                value = values[first] + fraction * (values[second] - values[first])
                polygon.append((point, value))
    if len(polygon) == 4:
        # Two corners on each side: corner 0 and another corner s on one side, t1 < t2 on the
        # other. The edges come in the order (0, t1), (0, t2), (s, t1), (s, t2); going round the
        # quadrilateral, consecutive edges share a corner, so the last two swap.
        polygon[2], polygon[3] = polygon[3], polygon[2]
    return polygon


def contour_segment(polygon, level):
    """The segment ((x1, y1), (x2, y2)) of the line value = level across a polygon from
    cut_tetrahedron, or None if the level misses it. The value is linear over the polygon, so the
    line crosses it at most once. As in the cut, a corner at the level counts as above it."""
    ends = []
    for index, ((x1, y1), value1) in enumerate(polygon):
        (x2, y2), value2 = polygon[(index + 1) % len(polygon)]
        if (value1 >= level) != (value2 >= level):
            fraction = (level - value1) / (value2 - value1)
            ends.append((x1 + fraction * (x2 - x1), y1 + fraction * (y2 - y1)))
    return (ends[0], ends[1]) if ends else None


# The dataviz skill's validated sequential blue, steps 100 to 450 (light mode). The darker steps
# 500 to 700 are left out so that dark ink (arrows, labels) keeps its contrast on every fill.
RAMP = ["#cce3fd", "#b6d5f8", "#9dc8f7", "#84b9f3", "#6aabf1", "#519ced", "#338ced", "#257de0"]


def ramp_colour(value, low, high):
    """The fill colour of value on a scale from low to high: the ramp's steps at equal intervals,
    blended linearly between them, and held at its ends outside the scale."""
    position = min(max((value - low) / (high - low), 0.0), 1.0) * (len(RAMP) - 1)
    step = min(int(position), len(RAMP) - 2)
    fraction = position - step
    start, end = RAMP[step], RAMP[step + 1]
    channels = []
    for offset in (1, 3, 5):
        first, second = int(start[offset:offset + 2], 16), int(end[offset:offset + 2], 16)
        channels.append(round(first + fraction * (second - first)))
    return "#" + "".join(f"{channel:02x}" for channel in channels)


def slice_cells(grid, scalar, vector, z):
    """The cut of every tetrahedron of grid that the plane at height z crosses, as a list of
    (polygon, (vx, vy)): the polygon from cut_tetrahedron with the named scalar point field's
    values, and the x and y of the named vector cell field, constant over the tetrahedron."""
    values = [value[0] for value in grid.point_data[scalar]]
    vectors = grid.cell_data[vector]
    cells = []
    for index, tetrahedron in enumerate(grid.tetrahedra):
        corners = [grid.points[point] for point in tetrahedron]
        polygon = cut_tetrahedron(corners, [values[point] for point in tetrahedron], z)
        if polygon:
            cells.append((polygon, vectors[index][:2]))
    return cells


def _contains(polygon, x, y):
    """Whether the convex polygon (a list of ((x, y), value)) contains the point, boundary
    included, whichever way round its corners go."""
    sides = set()
    for index, ((x1, y1), _) in enumerate(polygon):
        (x2, y2), _ = polygon[(index + 1) % len(polygon)]
        cross = (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1)
        if cross != 0.0:
            sides.add(cross > 0.0)
    return len(sides) < 2


def arrow_samples(cells, window, spacing):
    """Unit arrows (x, y, ux, uy) along the cells' vectors, at the centres of a grid of squares
    of side spacing over window = (xmin, xmax, ymin, ymax). A point in no cell, or in a cell whose
    vector is zero, gets no arrow."""
    xmin, xmax, ymin, ymax = window
    columns, rows = round((xmax - xmin) / spacing), round((ymax - ymin) / spacing)
    # Each cell is filed under every grid square its bounding box overlaps, so each point is
    # tested only against the cells near it.
    buckets = defaultdict(list)
    for cell in cells:
        xs = [x for (x, _), _ in cell[0]]
        ys = [y for (_, y), _ in cell[0]]
        for column in range(max(math.floor((min(xs) - xmin) / spacing), 0),
                            min(math.floor((max(xs) - xmin) / spacing), columns - 1) + 1):
            for row in range(max(math.floor((min(ys) - ymin) / spacing), 0),
                             min(math.floor((max(ys) - ymin) / spacing), rows - 1) + 1):
                buckets[(column, row)].append(cell)
    arrows = []
    for column in range(columns):
        for row in range(rows):
            x, y = xmin + (column + 0.5) * spacing, ymin + (row + 0.5) * spacing
            for polygon, (vx, vy) in buckets[(column, row)]:
                if _contains(polygon, x, y):
                    length = math.hypot(vx, vy)
                    if length > 0.0:
                        arrows.append((x, y, vx / length, vy / length))
                    break
    return arrows



def raster_values(cells, window, columns, rows):
    """The cells' value at the centre of each pixel of a columns x rows grid over window =
    (xmin, xmax, ymin, ymax), as a list of rows, top row first; None where no cell is. The value is
    linear over each cell, so splitting it into triangles from its first corner and interpolating
    in each gives it exactly."""
    xmin, xmax, ymin, ymax = window
    width, height = (xmax - xmin) / columns, (ymax - ymin) / rows
    values = [[None] * columns for _ in range(rows)]
    for polygon, _ in cells:
        for corner in range(1, len(polygon) - 1):
            (x0, y0), v0 = polygon[0]
            (x1, y1), v1 = polygon[corner]
            (x2, y2), v2 = polygon[corner + 1]
            area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
            if area == 0.0:
                continue
            # The pixels whose centres the triangle's bounding box could hold.
            first_column = max(math.ceil((min(x0, x1, x2) - xmin) / width - 0.5), 0)
            last_column = min(math.floor((max(x0, x1, x2) - xmin) / width - 0.5), columns - 1)
            first_row = max(math.ceil((ymax - max(y0, y1, y2)) / height - 0.5), 0)
            last_row = min(math.floor((ymax - min(y0, y1, y2)) / height - 0.5), rows - 1)
            for row in range(first_row, last_row + 1):
                y = ymax - (row + 0.5) * height
                for column in range(first_column, last_column + 1):
                    x = xmin + (column + 0.5) * width
                    weight1 = ((x - x0) * (y2 - y0) - (x2 - x0) * (y - y0)) / area
                    weight2 = ((x1 - x0) * (y - y0) - (x - x0) * (y1 - y0)) / area
                    if weight1 >= 0.0 and weight2 >= 0.0 and weight1 + weight2 <= 1.0:
                        values[row][column] = v0 + weight1 * (v1 - v0) + weight2 * (v2 - v0)
    return values


def png_bytes(pixels):
    """A PNG image of pixels, a list of rows (top first) of (red, green, blue, alpha) tuples:
    8 bits a channel, each row filtered by subtracting the row above (PNG filter type 2), which
    suits a smoothly varying image, then compressed."""
    def chunk(kind, body):
        return (struct.pack(">I", len(body)) + kind + body
                + struct.pack(">I", zlib.crc32(kind + body)))

    raw, previous = bytearray(), bytes(len(pixels[0]) * 4)
    for row in pixels:
        line = bytes(channel for pixel in row for channel in pixel)
        raw.append(2)
        raw.extend((current - above) % 256 for current, above in zip(line, previous))
        previous = line
    header = struct.pack(">IIBBBBB", len(pixels[0]), len(pixels), 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))

# The drawing's layout, in px: the plot area is PLOT_WIDTH wide, with margins for the title (top),
# the axes (left and bottom) and the colour bar (right); its height follows the window's shape.
WIDTH, LEFT, RIGHT, TOP, BOTTOM = 720, 70, 120, 40, 50
# The key's row, below the axes, when there is a key.
KEY_ROW = 24
PLOT_WIDTH = WIDTH - LEFT - RIGHT
# Each field arrow's length, in px.
ARROW = 14.0
# The potential image's pixels for each px of the drawing, so it stays sharp when enlarged.
RASTER_SCALE = 3
# The dataviz skill's light-mode inks and surface.
TEXT_PRIMARY, TEXT_SECONDARY, AXIS, SURFACE = "#191919", "#666666", "#c2c2c2", "#ffffff"


class _Frame:
    """Maps window coordinates (m) to the drawing's px, with y up."""

    def __init__(self, window):
        self.xmin, self.xmax, self.ymin, self.ymax = window
        self.scale = PLOT_WIDTH / (self.xmax - self.xmin)
        self.height = self.scale * (self.ymax - self.ymin)

    def point(self, x, y):
        return LEFT + (x - self.xmin) * self.scale, TOP + (self.ymax - y) * self.scale


def _potential_image(frame, cells, low, high, raster):
    """The cells' values over the plot area as an embedded PNG, each pixel the ramp colour of the
    value at its centre and transparent where no cell is; raster = (columns, rows), by default
    RASTER_SCALE pixels for each px of the drawing."""
    columns, rows = raster or (round(PLOT_WIDTH * RASTER_SCALE),
                               round(frame.height * RASTER_SCALE))
    window = (frame.xmin, frame.xmax, frame.ymin, frame.ymax)
    pixels = []
    for row in raster_values(cells, window, columns, rows):
        line = []
        for value in row:
            if value is None:
                line.append((0, 0, 0, 0))
            else:
                colour = ramp_colour(value, low, high)
                line.append(tuple(int(colour[i:i + 2], 16) for i in (1, 3, 5)) + (255,))
        pixels.append(line)
    data = base64.b64encode(png_bytes(pixels)).decode("ascii")
    return (f'<image class="potential" x="{LEFT}" y="{TOP}" width="{PLOT_WIDTH}" '
            f'height="{frame.height:.1f}" preserveAspectRatio="none" '
            f'href="data:image/png;base64,{data}"/>')


def _ticks(low, high, step):
    """The multiples of step from low to high, ends included (to rounding)."""
    first, last = math.ceil(low / step - 1e-9), math.floor(high / step + 1e-9)
    return [index * step for index in range(first, last + 1)]


def _axes(frame, tick, axis_unit, title):
    """The plot area's frame, tick labels every tick (in the axis unit), axis titles and title."""
    factor, unit = axis_unit
    bottom = TOP + frame.height
    parts = [f'<rect x="{LEFT}" y="{TOP}" width="{PLOT_WIDTH}" height="{frame.height:.1f}" '
             f'fill="none" stroke="{AXIS}" stroke-width="1"/>']
    for x in _ticks(frame.xmin, frame.xmax, tick):
        px, _ = frame.point(x, frame.ymin)
        parts.append(f'<line x1="{px:.1f}" y1="{bottom:.1f}" x2="{px:.1f}" y2="{bottom + 5:.1f}" '
                     f'stroke="{AXIS}"/>')
        parts.append(f'<text class="tick-x" x="{px:.1f}" y="{bottom + 19:.1f}" '
                     f'text-anchor="middle">{x * factor + 0.0:g}</text>')
    for y in _ticks(frame.ymin, frame.ymax, tick):
        _, py = frame.point(frame.xmin, y)
        parts.append(f'<line x1="{LEFT - 5}" y1="{py:.1f}" x2="{LEFT}" y2="{py:.1f}" '
                     f'stroke="{AXIS}"/>')
        parts.append(f'<text class="tick-y" data-y="{py:.1f}" x="{LEFT - 9}" y="{py + 4:.1f}" '
                     f'text-anchor="end">{y * factor + 0.0:g}</text>')
    parts.append(f'<text class="axis-title" x="{LEFT + PLOT_WIDTH / 2:.1f}" y="{bottom + 40:.1f}" '
                 f'text-anchor="middle">x ({unit})</text>')
    parts.append(f'<text class="axis-title" x="18" y="{TOP + frame.height / 2:.1f}" '
                 f'text-anchor="middle" '
                 f'transform="rotate(-90 18 {TOP + frame.height / 2:.1f})">y ({unit})</text>')
    parts.append(f'<text class="title" x="{LEFT}" y="{TOP - 16}" font-size="15">{title}</text>')
    return parts


def _colour_bar(frame, scale, levels):
    """The scale's colour bar in the right margin, low at the bottom, with three ticks, and a
    line across it at each contour level, in the contours' ink, so the lines read against it."""
    low, high, label = scale
    left, width, segments = LEFT + PLOT_WIDTH + 24, 16, 48
    parts = []
    for index in range(segments):
        y = TOP + frame.height * (segments - 1 - index) / segments
        colour = ramp_colour(low + (high - low) * index / (segments - 1), low, high)
        parts.append(f'<rect class="bar" x="{left}" y="{y:.1f}" width="{width}" '
                     f'height="{frame.height / segments + 0.5:.1f}" fill="{colour}"/>')
    for value in (low, (low + high) / 2, high):
        py = TOP + frame.height * (high - value) / (high - low)
        parts.append(f'<text class="bar-tick" data-y="{py:.1f}" x="{left + width + 6}" '
                     f'y="{py + 4:.1f}">{value:g}</text>')
    for level in levels:
        py = TOP + frame.height * (high - level) / (high - low)
        parts.append(f'<line class="bar-level" data-level="{level:g}" x1="{left}" y1="{py:.1f}" '
                     f'x2="{left + width}" y2="{py:.1f}" stroke="{TEXT_SECONDARY}" '
                     f'stroke-width="0.8"/>')
    middle = TOP + frame.height / 2
    parts.append(f'<text class="bar-label" x="{WIDTH - 12}" y="{middle:.1f}" text-anchor="middle" '
                 f'transform="rotate(-90 {WIDTH - 12} {middle:.1f})">{label}</text>')
    return parts


def _key(frame, key):
    """The key's row below the axes: for each (kind, text), a sample of the contour line or the
    arrow, then its text."""
    y = TOP + frame.height + BOTTOM + 12
    x = LEFT
    parts = []
    for kind, text in key:
        if kind == "contour":
            parts.append(f'<line class="key-contour" x1="{x}" y1="{y:.1f}" x2="{x + 24}" '
                         f'y2="{y:.1f}" stroke="{TEXT_SECONDARY}" stroke-width="0.8"/>')
        else:
            parts.append(f'<line class="key-arrow" x1="{x + 2}" y1="{y:.1f}" x2="{x + 22}" '
                         f'y2="{y:.1f}" stroke="{TEXT_PRIMARY}" stroke-width="1.2" '
                         f'marker-end="url(#head)"/>')
        parts.append(f'<text class="key-text" x="{x + 30}" y="{y + 4:.1f}">{text}</text>')
        # The text's width at 13 px, estimated, and a gap before the next entry.
        x += 30 + round(7 * len(text)) + 28
    return parts


def slice_svg(cells, window, scale, levels=(), arrows=(), discs=(), title="", tick=1e-3,
              axis_unit=(1e3, "mm"), raster=None, arrow_length=ARROW, key=()):
    """An SVG drawing of the cut cells over window = (xmin, xmax, ymin, ymax): their values as an
    image on scale = (low, high, label), sampled on raster = (columns, rows) pixels (see
    _potential_image); over it, clipped to the plot area, a contour line at each of levels,
    arrows (x, y, ux, uy) from arrow_samples, arrow_length px long, and discs (x, y, radius, label), such as the
    conductors the slice cuts; then the axes, with tick labels every tick (m) in
    axis_unit = (factor, name), the title, the scale's colour bar, and, if key lists any
    (kind, text) entries ("contour" or "arrow"), a row naming them below the axes."""
    frame = _Frame(window)
    low, high, _ = scale
    height = TOP + frame.height + BOTTOM + (KEY_ROW if key else 0)
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{height:.0f}" '
             f'viewBox="0 0 {WIDTH} {height:.0f}">',
             f'<style>text {{ font-family: sans-serif; font-size: 13px; fill: {TEXT_PRIMARY}; }} '
             f'.tick-x, .tick-y, .axis-title, .bar-tick {{ fill: {TEXT_SECONDARY}; }}</style>',
             f'<rect width="{WIDTH}" height="{height:.0f}" fill="{SURFACE}"/>',
             f'<clipPath id="plot"><rect x="{LEFT}" y="{TOP}" width="{PLOT_WIDTH}" '
             f'height="{frame.height:.1f}"/></clipPath>',
             f'<marker id="head" viewBox="0 0 6 6" refX="5" refY="3" markerWidth="5" '
             f'markerHeight="5" orient="auto"><path d="M0,0L6,3L0,6z" fill="{TEXT_PRIMARY}"/>'
             f'</marker>',
             _potential_image(frame, cells, low, high, raster),
             '<g clip-path="url(#plot)">']
    for level in levels:
        moves = []
        for polygon, _ in cells:
            segment = contour_segment(polygon, level)
            if segment is not None:
                (x1, y1), (x2, y2) = (frame.point(*end) for end in segment)
                moves.append(f"M{x1:.1f},{y1:.1f}L{x2:.1f},{y2:.1f}")
        if moves:
            parts.append(f'<path class="contour" data-level="{level:g}" d="{"".join(moves)}" '
                         f'fill="none" stroke="{TEXT_SECONDARY}" stroke-width="0.8"/>')
    for x, y, ux, uy in arrows:
        px, py = frame.point(x, y)
        dx, dy = ux * arrow_length / 2, -uy * arrow_length / 2
        # The stroke, and the head drawn in stroke widths, scale with the arrow.
        parts.append(f'<line class="arrow" x1="{px - dx:.1f}" y1="{py - dy:.1f}" '
                     f'x2="{px + dx:.1f}" y2="{py + dy:.1f}" stroke="{TEXT_PRIMARY}" '
                     f'stroke-width="{1.2 * arrow_length / ARROW:.2f}" marker-end="url(#head)"/>')
    for x, y, radius, label in discs:
        px, py = frame.point(x, y)
        parts.append(f'<circle class="disc" cx="{px:.1f}" cy="{py:.1f}" r="{radius * frame.scale:.1f}" '
                     f'fill="{AXIS}" stroke="{TEXT_SECONDARY}" stroke-width="1"/>')
        parts.append(f'<text class="disc-label" x="{px:.1f}" y="{py + 4:.1f}" '
                     f'text-anchor="middle">{label}</text>')
    parts.append("</g>")
    parts.extend(_axes(frame, tick, axis_unit, title))
    parts.extend(_colour_bar(frame, scale, levels))
    parts.extend(_key(frame, key))
    parts.append("</svg>")
    return "\n".join(parts)


def _numbers(text, count=None):
    values = [float(value) for value in text.split(",")]
    if count is not None and len(values) != count:
        raise argparse.ArgumentTypeError(f"expected {count} comma-separated numbers: {text}")
    return tuple(values)


def _scale(text):
    low, high, label = text.split(",", 2)
    return float(low), float(high), label


def _disc(text):
    x, y, radius, label = text.split(",", 3)
    return float(x), float(y), float(radius), label


def main(argv=None):
    """Runs the command line; returns the exit status."""
    parser = argparse.ArgumentParser(description="Draw a plane slice of a .vtu solution as SVG.")
    parser.add_argument("vtu", type=Path)
    parser.add_argument("svg", type=Path)
    parser.add_argument("--window", type=lambda text: _numbers(text, 4), required=True)
    parser.add_argument("--scale", type=_scale, required=True)
    parser.add_argument("--scalar", default="potential")
    parser.add_argument("--vector", default="electricField")
    parser.add_argument("--z", type=float, default=0.0)
    parser.add_argument("--levels", type=_numbers, default=())
    parser.add_argument("--arrow-spacing", type=float)
    parser.add_argument("--disc", type=_disc, action="append", default=[])
    parser.add_argument("--title", default="")
    parser.add_argument("--tick", type=float, default=1e-3)
    parser.add_argument("--raster-scale", type=float, default=RASTER_SCALE)
    parser.add_argument("--key", type=lambda text: tuple(text.split(",", 1)), action="append",
                        default=[])
    arguments = parser.parse_args(argv)
    grid = read_vtu(arguments.vtu.read_text())
    for kind, fields, name in (("point", grid.point_data, arguments.scalar),
                               ("cell", grid.cell_data, arguments.vector)):
        if name not in fields:
            parser.error(f'{arguments.vtu}: no {kind} field "{name}"; it has: {", ".join(fields)}')
    cells = slice_cells(grid, arguments.scalar, arguments.vector, arguments.z)
    arrows = ([] if arguments.arrow_spacing is None
              else arrow_samples(cells, arguments.window, arguments.arrow_spacing))
    xmin, xmax, ymin, ymax = arguments.window
    px_per_metre = PLOT_WIDTH / (xmax - xmin)
    raster = (round(PLOT_WIDTH * arguments.raster_scale),
              round(px_per_metre * (ymax - ymin) * arguments.raster_scale))
    # Arrows three quarters of their spacing long, so neighbours never touch.
    arrow_length = (ARROW if arguments.arrow_spacing is None
                    else 0.75 * arguments.arrow_spacing * px_per_metre)
    arguments.svg.write_text(slice_svg(cells, arguments.window, arguments.scale,
                                       levels=arguments.levels, arrows=arrows,
                                       discs=arguments.disc, title=arguments.title,
                                       tick=arguments.tick, raster=raster,
                                       arrow_length=arrow_length, key=arguments.key) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
