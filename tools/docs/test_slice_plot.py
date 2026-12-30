"""Tests for slice_plot.py. Run with: python3 -m unittest discover -s tools/docs"""

import base64
import contextlib
import io
import math
import struct
import tempfile
import zlib
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

from slice_plot import (arrow_samples, contour_segment, cut_tetrahedron, ramp_colour, read_vtu,
                        main, png_bytes, raster_values, slice_cells, slice_svg)

# Two tetrahedra sharing a face, written as ets::writeVtu writes ASCII files.
TWO_TETRAHEDRA_VTU = """<?xml version="1.0"?>
<VTKFile type="UnstructuredGrid" version="1.0" byte_order="LittleEndian" header_type="UInt64">
  <UnstructuredGrid>
    <Piece NumberOfPoints="5" NumberOfCells="2">
      <PointData>
        <DataArray type="Float64" Name="potential" NumberOfComponents="1" format="ascii">
          0
          0.5
          -1.25
          0.001
          0.1
        </DataArray>
      </PointData>
      <CellData>
        <DataArray type="UInt32" Name="region" format="ascii">
          0
          1
        </DataArray>
        <DataArray type="Float64" Name="electricField" NumberOfComponents="3" format="ascii">
          1 0 -2500000
          0 3e-07 4
        </DataArray>
      </CellData>
      <Points>
        <DataArray type="Float64" NumberOfComponents="3" format="ascii">
          0 0 0
          1 0 0
          0 1 0
          0 0 1
          1 1 1
        </DataArray>
      </Points>
      <Cells>
        <DataArray type="Int64" Name="connectivity" format="ascii">
          0 1 2 3
          1 2 3 4
        </DataArray>
        <DataArray type="Int64" Name="offsets" format="ascii">
          4
          8
        </DataArray>
        <DataArray type="UInt8" Name="types" format="ascii">
          10
          10
        </DataArray>
      </Cells>
    </Piece>
  </UnstructuredGrid>
</VTKFile>
"""


class ReadVtuAcceptedInputs(unittest.TestCase):
    def test_reads_points_tetrahedra_and_fields(self):
        expected_points = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0),
                           (1.0, 1.0, 1.0)]
        expected_tetrahedra = [(0, 1, 2, 3), (1, 2, 3, 4)]
        expected_potential = [(0.0,), (0.5,), (-1.25,), (0.001,), (0.1,)]
        expected_field = [(1.0, 0.0, -2.5e6), (0.0, 3e-7, 4.0)]

        grid = read_vtu(TWO_TETRAHEDRA_VTU)

        self.assertEqual(grid.points, expected_points)
        self.assertEqual(grid.tetrahedra, expected_tetrahedra)
        self.assertEqual(grid.point_data["potential"], expected_potential)
        self.assertEqual(grid.cell_data["electricField"], expected_field)


class ReadVtuRejectedInputs(unittest.TestCase):
    def test_rejects_a_binary_file_naming_the_array_and_its_format(self):
        binary = TWO_TETRAHEDRA_VTU.replace(
            'Name="potential" NumberOfComponents="1" format="ascii"',
            'Name="potential" NumberOfComponents="1" format="appended" offset="0"')

        with self.assertRaisesRegex(ValueError, 'potential: format "appended", expected "ascii"'):
            read_vtu(binary)


# A tetrahedron with corners at heights 0, 1, 2 and 3, and values that are not linear in z, so
# each cut point's value depends on which edge it is on. Cuts at z = 0.75 and z = 1.5 fall at
# binary fractions of each edge, so the expected points are exact.
CORNERS = [(0.0, 0.0, 0.0), (1.0, 0.0, 1.0), (0.0, 1.0, 2.0), (2.0, 1.0, 3.0)]
VALUES = [10.0, 20.0, 40.0, 80.0]


class CutTetrahedronMissing(unittest.TestCase):
    def test_gives_nothing_for_a_plane_that_misses_it_or_only_touches_it(self):
        # Corners at the plane's height count as above it, so a corner touching the plane from
        # above cuts nothing, and a face lying in the plane belongs to the tetrahedron below.
        for name, z in [("below every corner", -0.5), ("above every corner", 3.5),
                        ("touching the lowest corner", 0.0)]:
            with self.subTest(name):
                self.assertEqual(cut_tetrahedron(CORNERS, VALUES, z), [])



class CutTetrahedronTriangle(unittest.TestCase):
    def test_cuts_a_triangle_when_one_corner_is_below_the_plane(self):
        # The plane z = 0.75 crosses the three edges from the lowest corner, at 3/4, 3/8 and 1/4
        # of their length.
        expected = [((0.75, 0.0), 17.5), ((0.0, 0.375), 21.25), ((0.5, 0.25), 27.5)]

        polygon = cut_tetrahedron(CORNERS, VALUES, 0.75)

        self.assertCountEqual(polygon, expected)



def is_same_cycle(polygon, cycle):
    """Whether polygon lists the corners of cycle in the same cyclic order, either way round."""
    if len(polygon) != len(cycle) or not polygon:
        return False
    for corners in (list(cycle), list(reversed(cycle))):
        if polygon[0] in corners:
            start = corners.index(polygon[0])
            if corners[start:] + corners[:start] == list(polygon):
                return True
    return False


class CutTetrahedronQuadrilateral(unittest.TestCase):
    def test_cuts_a_quadrilateral_in_cyclic_order_when_two_corners_are_below_the_plane(self):
        # The plane z = 1.5 crosses the four edges from the two lower corners to the two upper
        # ones. Going round the quadrilateral, consecutive corners are on edges sharing a
        # tetrahedron corner: (0, 2), (0, 3), (1, 3), (1, 2).
        expected_cycle = [((0.0, 0.75), 32.5), ((1.0, 0.5), 45.0), ((1.25, 0.25), 35.0),
                          ((0.5, 0.5), 30.0)]

        polygon = cut_tetrahedron(CORNERS, VALUES, 1.5)

        self.assertTrue(is_same_cycle(polygon, expected_cycle), polygon)



# A triangle from a cut, with values 0, 2 and 4 at its corners.
TRIANGLE = [((0.0, 0.0), 0.0), ((2.0, 0.0), 2.0), ((0.0, 2.0), 4.0)]


class ContourSegmentMissing(unittest.TestCase):
    def test_gives_nothing_for_a_level_outside_the_polygons_values(self):
        # As in the cut, a corner at the level counts as above it, so a level at the lowest
        # value only touches the polygon.
        for name, level in [("below every value", -1.0), ("above every value", 5.0),
                            ("at the lowest value", 0.0)]:
            with self.subTest(name):
                self.assertIsNone(contour_segment(TRIANGLE, level))



class ContourSegmentCrossing(unittest.TestCase):
    def test_joins_the_points_where_the_level_crosses_two_edges(self):
        # Value 1 is half way along the edge from 0 to 2, and a quarter of the way along the edge
        # from 0 to 4; the edge from 2 to 4 lies wholly above it.
        expected_ends = [(1.0, 0.0), (0.0, 0.5)]

        segment = contour_segment(TRIANGLE, 1.0)

        self.assertIsNotNone(segment)
        self.assertCountEqual(segment, expected_ends)



class RampColour(unittest.TestCase):
    def test_runs_through_the_sequential_blue_steps_and_holds_at_the_ends(self):
        # The dataviz skill's sequential blue, steps 100 to 450: seven equal intervals, so on a
        # scale from 0 to 7 each whole number is a step.
        # A fifth of the way from step 100 (204, 227, 253) to step 150 (182, 213, 248) is
        # (199.6, 224.2, 252), which rounds to (200, 224, 252).
        cases = [("lowest", 0.0, "#cce3fd"), ("between steps", 0.2, "#c8e0fc"),
                 ("step 150", 1.0, "#b6d5f8"),
                 ("step 300", 4.0, "#6aabf1"), ("highest", 7.0, "#257de0"),
                 ("below the scale", -2.0, "#cce3fd"), ("above the scale", 9.0, "#257de0")]
        for name, value, expected in cases:
            with self.subTest(name):
                self.assertEqual(ramp_colour(value, 0.0, 7.0), expected)



class SliceCells(unittest.TestCase):
    def test_pairs_each_crossed_tetrahedrons_cut_with_its_vector_in_the_plane(self):
        # At z = 0.5 the first tetrahedron (one corner above) gives a triangle, the second (two
        # corners above) a quadrilateral; each carries the x and y of its cell's field.
        expected_corner_counts = [3, 4]
        expected_vectors = [(1.0, 0.0), (0.0, 3e-7)]

        cells = slice_cells(read_vtu(TWO_TETRAHEDRA_VTU), "potential", "electricField", 0.5)

        self.assertEqual([len(polygon) for polygon, _ in cells], expected_corner_counts)
        self.assertEqual([vector for _, vector in cells], expected_vectors)

    def test_interpolates_the_named_scalar_point_field(self):
        # The first tetrahedron's corners below the plane have potentials 0, 0.5 and -1.25, the
        # one above 0.001; the plane is half way up each edge.
        expected_values = [0.0005, 0.2505, -0.6245]

        cells = slice_cells(read_vtu(TWO_TETRAHEDRA_VTU), "potential", "electricField", 0.5)

        self.assertEqual(len(cells), 2)
        polygon, _ = cells[0]
        for value, expected in zip(sorted(value for _, value in polygon), sorted(expected_values)):
            self.assertAlmostEqual(value, expected, places=12)



def square(x, y):
    """A unit square cell with its lower left corner at (x, y), its values all 0."""
    return [((x, y), 0.0), ((x + 1.0, y), 0.0), ((x + 1.0, y + 1.0), 0.0), ((x, y + 1.0), 0.0)]


class ArrowSamples(unittest.TestCase):
    def test_points_a_unit_arrow_along_the_vector_of_the_cell_under_each_grid_point(self):
        # Grid points at the centres of three unit squares across the window: the first lies in
        # a cell with vector (3, 4), the second in one with no field, the third in no cell.
        cells = [(square(0.0, 0.0), (3.0, 4.0)), (square(1.0, 0.0), (0.0, 0.0))]
        window = (0.0, 3.0, 0.0, 1.0)
        expected = [(0.5, 0.5, 0.6, 0.8)]

        arrows = arrow_samples(cells, window, 1.0)

        self.assertEqual(len(arrows), len(expected))
        for arrow, expected_arrow in zip(arrows, expected):
            for value, expected_value in zip(arrow, expected_arrow):
                self.assertAlmostEqual(value, expected_value, places=12)



SVG = "{http://www.w3.org/2000/svg}"


def elements(svg_text, tag, css_class):
    """The SVG elements with this tag and class, in document order."""
    return [element for element in ET.fromstring(svg_text).iter(SVG + tag)
            if element.get("class") == css_class]


def square_valued(x, y, value):
    """A unit square cell with its lower left corner at (x, y), its values all value."""
    return [(corner, value) for corner, _ in square(x, y)]


# A window two units wide and one high: the plot area is 530 px wide from x = 70, so a unit is
# 265 px, and runs from y = 40 at the window's top to y = 305 at its bottom.
WINDOW = (0.0, 2.0, 0.0, 1.0)
SCALE = (0.0, 7.0, "potential (V)")


class SliceSvgPotential(unittest.TestCase):
    def test_paints_each_pixel_of_the_plot_area_the_colour_of_the_value_at_its_centre(self):
        # A unit square cell whose value is 4x, sampled on a 4 x 2 grid over the window: pixel
        # centres at x = 0.25 and 0.75 have values 1 and 3, ramp steps 150 and 250 on a scale
        # from 0 to 7. The right half lies in no cell and stays transparent.
        rising = [((0.0, 0.0), 0.0), ((1.0, 0.0), 4.0), ((1.0, 1.0), 4.0), ((0.0, 1.0), 0.0)]
        step_150, step_250, empty = (182, 213, 248, 255), (132, 185, 243, 255), (0, 0, 0, 0)
        expected_row = [step_150, step_250, empty, empty]
        expected_placement = {"x": "70", "y": "40", "width": "530", "height": "265.0"}

        svg_text = slice_svg([(rising, (0.0, 0.0))], WINDOW, SCALE, raster=(4, 2))
        images = elements(svg_text, "image", "potential")

        self.assertEqual(len(images), 1)
        self.assertEqual({key: images[0].get(key) for key in expected_placement},
                         expected_placement)
        href = images[0].get("href", "")
        self.assertTrue(href.startswith("data:image/png;base64,"))
        width, height, rows = decode_png(base64.b64decode(href[len("data:image/png;base64,"):]))
        self.assertEqual((width, height), (4, 2))
        self.assertEqual(rows, [expected_row, expected_row])


class SliceSvgClip(unittest.TestCase):
    def test_clips_the_lines_and_arrows_drawn_over_the_potential_to_the_plot_area(self):
        arrows = [(1.9, 0.5, 1.0, 0.0)]
        expected_rectangle = {"x": "70", "y": "40", "width": "530", "height": "265.0"}

        root = ET.fromstring(slice_svg([], WINDOW, SCALE, arrows=arrows, raster=(4, 2)))
        clips = {clip.get("id"): clip.find(SVG + "rect") for clip in root.iter(SVG + "clipPath")}
        groups = [group for group in root.iter(SVG + "g") if group.find(SVG + "line") is not None]

        self.assertEqual(len(groups), 1)
        clip_id = groups[0].get("clip-path", "")[len("url(#"):-1]
        self.assertIn(clip_id, clips)
        self.assertEqual({key: clips[clip_id].get(key) for key in expected_rectangle},
                         expected_rectangle)


class SliceSvgContours(unittest.TestCase):
    def test_draws_one_path_per_level_through_the_cells_it_crosses(self):
        # The cell's values rise from 0 on its left side to 1 on its right, so level 0.5 runs up
        # its middle, x = 0.5 (202.5 px); level 3 crosses no cell and draws nothing.
        rising = [((0.0, 0.0), 0.0), ((1.0, 0.0), 1.0), ((1.0, 1.0), 1.0), ((0.0, 1.0), 0.0)]
        cells = [(rising, (0.0, 0.0))]
        expected_levels = ["0.5"]
        expected_path = "M202.5,305.0L202.5,40.0"

        drawn = elements(slice_svg(cells, WINDOW, SCALE, levels=(0.5, 3.0), raster=(4, 2)),
                         "path", "contour")

        self.assertEqual([path.get("data-level") for path in drawn], expected_levels)
        self.assertEqual(drawn[0].get("d"), expected_path)



class SliceSvgArrows(unittest.TestCase):
    def test_draws_each_arrow_14_px_long_centred_on_its_point_with_its_head_forward(self):
        # Both arrows are at (0.5, 0.5), 202.5 px across and 172.5 px down; one points along x,
        # the other along y, which is up the page.
        arrows = [(0.5, 0.5, 1.0, 0.0), (0.5, 0.5, 0.0, 1.0)]
        expected_ends = [("195.5", "172.5", "209.5", "172.5"), ("202.5", "179.5", "202.5", "165.5")]

        drawn = elements(slice_svg([], WINDOW, SCALE, arrows=arrows, raster=(4, 2)), "line", "arrow")

        self.assertEqual([(line.get("x1"), line.get("y1"), line.get("x2"), line.get("y2"))
                          for line in drawn], expected_ends)
        self.assertTrue(all(line.get("marker-end") == "url(#head)" for line in drawn))

    def test_draws_arrows_of_the_length_asked(self):
        # A 10 px arrow along x at (0.5, 0.5): 5 px either side of 202.5 px.
        expected_ends = [("197.5", "172.5", "207.5", "172.5")]

        drawn = elements(slice_svg([], WINDOW, SCALE, arrows=[(0.5, 0.5, 1.0, 0.0)],
                                   arrow_length=10.0, raster=(4, 2)), "line", "arrow")

        self.assertEqual([(line.get("x1"), line.get("y1"), line.get("x2"), line.get("y2"))
                          for line in drawn], expected_ends)



class SliceSvgDiscs(unittest.TestCase):
    def test_draws_each_disc_at_its_centre_and_radius_with_its_label(self):
        # Centre (0.5, 0.5) is at (202.5, 172.5) px; radius 0.25 is 66.25 px.
        discs = [(0.5, 0.5, 0.25, "+1 V"), (1.5, 0.5, 0.125, "0 V")]
        expected_circles = [("202.5", "172.5", "66.2"), ("467.5", "172.5", "33.1")]
        expected_labels = [("202.5", "+1 V"), ("467.5", "0 V")]

        svg_text = slice_svg([], WINDOW, SCALE, discs=discs, raster=(4, 2))
        circles = elements(svg_text, "circle", "disc")
        labels = elements(svg_text, "text", "disc-label")

        self.assertEqual([(circle.get("cx"), circle.get("cy"), circle.get("r"))
                          for circle in circles], expected_circles)
        self.assertEqual([(label.get("x"), label.text) for label in labels], expected_labels)



class SliceSvgKey(unittest.TestCase):
    def test_names_each_overlay_beside_a_sample_of_it_in_a_row_below_the_axes(self):
        key = [("contour", "Equipotentials, every 0.1 V"), ("arrow", "Direction of E")]
        expected_texts = ["Equipotentials, every 0.1 V", "Direction of E"]
        # The drawing grows by the key's 24 px row: 40 + 265 + 50 + 24.
        expected_height = "379"

        svg_text = slice_svg([], WINDOW, SCALE, key=key, raster=(4, 2))
        root = ET.fromstring(svg_text)

        self.assertEqual([text.text for text in elements(svg_text, "text", "key-text")],
                         expected_texts)
        self.assertEqual(len(elements(svg_text, "line", "key-contour")), 1)
        samples = elements(svg_text, "line", "key-arrow")
        self.assertEqual(len(samples), 1)
        self.assertEqual(samples[0].get("marker-end"), "url(#head)")
        self.assertEqual(root.get("height"), expected_height)

    def test_adds_no_row_without_a_key(self):
        expected_height = "355"  # 40 + 265 + 50

        root = ET.fromstring(slice_svg([], WINDOW, SCALE, raster=(4, 2)))

        self.assertEqual(root.get("height"), expected_height)
        self.assertEqual(len(root.findall(f".//{SVG}text[@class='key-text']")), 0)

class SliceSvgAxes(unittest.TestCase):
    def test_labels_ticks_in_the_axis_unit_and_titles_the_axes_and_the_figure(self):
        # Ticks every 0.5 m, labelled in units of 0.1 m ("dm") to show the conversion.
        expected_x_ticks = [("70.0", "0"), ("202.5", "5"), ("335.0", "10"), ("467.5", "15"),
                            ("600.0", "20")]
        expected_y_ticks = [("305.0", "0"), ("172.5", "5"), ("40.0", "10")]
        expected_titles = {"axis-title": ["x (dm)", "y (dm)"], "title": ["Two cells"]}

        svg_text = slice_svg([], WINDOW, SCALE, title="Two cells", tick=0.5,
                             axis_unit=(10.0, "dm"), raster=(4, 2))
        x_ticks = [(text.get("x"), text.text) for text in elements(svg_text, "text", "tick-x")]
        y_ticks = [(text.get("data-y"), text.text) for text in elements(svg_text, "text", "tick-y")]
        titles = {css: [text.text for text in elements(svg_text, "text", css)]
                  for css in expected_titles}

        self.assertEqual(x_ticks, expected_x_ticks)
        self.assertEqual(y_ticks, expected_y_ticks)
        self.assertEqual(titles, expected_titles)



class SliceSvgColourBar(unittest.TestCase):
    def test_shows_the_ramp_from_low_at_the_bottom_to_high_at_the_top_with_its_label(self):
        expected_ticks = [("305.0", "0"), ("172.5", "3.5"), ("40.0", "7")]
        expected_end_fills = ("#cce3fd", "#257de0")

        svg_text = slice_svg([], WINDOW, SCALE, raster=(4, 2))
        ticks = [(text.get("data-y"), text.text) for text in elements(svg_text, "text", "bar-tick")]
        segments = elements(svg_text, "rect", "bar")
        labels = [text.text for text in elements(svg_text, "text", "bar-label")]

        self.assertEqual(ticks, expected_ticks)
        self.assertGreater(len(segments), 1)
        lowest = max(segments, key=lambda segment: float(segment.get("y")))
        highest = min(segments, key=lambda segment: float(segment.get("y")))
        self.assertEqual((lowest.get("fill"), highest.get("fill")), expected_end_fills)
        self.assertEqual(labels, ["potential (V)"])

    def test_marks_each_contour_level_across_the_bar(self):
        # On the bar from 305 px (0) up to 40 px (7), level 1 is at 305 - 265 / 7 = 267.1 px and
        # level 3.5 at 172.5 px.
        expected_marks = [("1", "267.1"), ("3.5", "172.5")]

        svg_text = slice_svg([], WINDOW, SCALE, levels=(1.0, 3.5), raster=(4, 2))
        marks = elements(svg_text, "line", "bar-level")

        self.assertEqual([(mark.get("data-level"), mark.get("y1")) for mark in marks],
                         expected_marks)
        self.assertTrue(all(mark.get("y1") == mark.get("y2") for mark in marks))



class MainAcceptedInputs(unittest.TestCase):
    def test_slices_a_vtu_file_into_an_svg_file(self):
        # The plane z = 0.5 cuts both tetrahedra; the first's field (1, 0) points along x.
        arguments = ["--scalar", "potential", "--vector", "electricField", "--z", "0.5",
                     "--window=0,1,0,1", "--scale=-1,1,potential (V)", "--levels=0,0.25",
                     "--arrow-spacing", "0.25", "--disc=0.9,0.9,0.05,+1 V", "--title", "Test",
                     "--tick", "0.5", "--raster-scale", "0.02",
                     "--key=contour,Equipotentials, every 0.25 V", "--key=arrow,Direction of E"]
        expected_key = ["Equipotentials, every 0.25 V", "Direction of E"]
        # The 1 m square window is 530 px wide and high: 0.02 pixels a px gives an 11 x 11 image.
        # Arrows are three quarters of their spacing long: 0.75 x 0.25 m x 530 px/m = 99.375 px.
        expected_image_size = (11, 11)
        expected_arrow_length = 99.375
        expected_title = ["Test"]

        with tempfile.TemporaryDirectory() as directory:
            vtu, svg = Path(directory, "in.vtu"), Path(directory, "out.svg")
            vtu.write_text(TWO_TETRAHEDRA_VTU)
            status = main([str(vtu), str(svg)] + arguments)
            svg_text = svg.read_text() if svg.exists() else "<svg xmlns='http://www.w3.org/2000/svg'/>"

        self.assertEqual(status, 0)
        images = elements(svg_text, "image", "potential")
        self.assertEqual(len(images), 1)
        width, height, _ = decode_png(base64.b64decode(images[0].get("href").split(",", 1)[1]))
        self.assertEqual((width, height), expected_image_size)
        arrows = elements(svg_text, "line", "arrow")
        self.assertGreater(len(arrows), 0)
        x1, y1, x2, y2 = (float(arrows[0].get(key)) for key in ("x1", "y1", "x2", "y2"))
        self.assertAlmostEqual(math.hypot(x2 - x1, y2 - y1), expected_arrow_length, delta=0.15)
        self.assertEqual([text.text for text in elements(svg_text, "text", "title")],
                         expected_title)
        self.assertEqual(len(elements(svg_text, "circle", "disc")), 1)
        self.assertEqual([text.text for text in elements(svg_text, "text", "key-text")],
                         expected_key)



class MainRejectedInputs(unittest.TestCase):
    def test_rejects_a_field_the_file_lacks_naming_the_fields_it_has(self):
        cases = [("point field", ["--scalar", "phi"], 'no point field "phi"; it has: potential'),
                 ("cell field", ["--vector", "E"],
                  'no cell field "E"; it has: region, electricField')]
        for name, field_arguments, expected_message in cases:
            with self.subTest(name), tempfile.TemporaryDirectory() as directory:
                vtu, svg = Path(directory, "in.vtu"), Path(directory, "out.svg")
                vtu.write_text(TWO_TETRAHEDRA_VTU)
                errors = io.StringIO()
                with contextlib.redirect_stderr(errors), self.assertRaises(SystemExit) as caught:
                    main([str(vtu), str(svg), "--window=0,1,0,1", "--scale=0,1,V"]
                         + field_arguments)

                self.assertEqual(caught.exception.code, 2)
                self.assertIn(expected_message, errors.getvalue())
                self.assertFalse(svg.exists())



class RasterValues(unittest.TestCase):
    def test_interpolates_the_value_at_each_pixel_centre_and_leaves_pixels_in_no_cell_empty(self):
        # A unit square cell whose value is x + 2y, in a window two units wide: a 4 x 2 grid of
        # pixels half a unit square, listed top row first. The right half lies in no cell.
        linear = [((0.0, 0.0), 0.0), ((1.0, 0.0), 1.0), ((1.0, 1.0), 3.0), ((0.0, 1.0), 2.0)]
        expected = [[1.75, 2.25, None, None], [0.75, 1.25, None, None]]

        values = raster_values([(linear, (0.0, 0.0))], WINDOW, 4, 2)

        self.assertEqual([[value is None for value in row] for row in values],
                         [[value is None for value in row] for row in expected])
        for row, expected_row in zip(values, expected):
            for value, expected_value in zip(row, expected_row):
                if expected_value is not None:
                    self.assertAlmostEqual(value, expected_value, places=12)

    def test_leaves_empty_the_pixels_a_triangular_cell_does_not_hold_inside_its_bounding_box(self):
        # The triangle (0, 0), (1, 0), (0, 0.9), valued 4x, holds only the pixel centre
        # (0.25, 0.25); the centres (0.75, 0.25), (0.25, 0.75) and (0.75, 0.75) lie in its bounding
        # box but beyond its long side.
        triangle = [((0.0, 0.0), 0.0), ((1.0, 0.0), 4.0), ((0.0, 0.9), 0.0)]
        expected_filled = [[False, False, False, False], [True, False, False, False]]

        values = raster_values([(triangle, (0.0, 0.0))], WINDOW, 4, 2)

        self.assertEqual([[value is not None for value in row] for row in values], expected_filled)
        self.assertAlmostEqual(values[1][0], 1.0, places=12)


def decode_png(data):
    """The (width, height, rows of RGBA tuples) of an 8-bit RGBA PNG, written independently of
    png_bytes from the PNG specification: chunks of length, type, data and CRC; IHDR first; the
    IDAT data zlib-compressed rows, each led by its filter type (0 none, 1 left, 2 up)."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG signature"
    position, chunks = 8, []
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position:position + 8])
        body = data[position + 8:position + 8 + length]
        crc = struct.unpack(">I", data[position + 8 + length:position + 12 + length])[0]
        assert crc == zlib.crc32(kind + body), f"bad CRC in {kind}"
        chunks.append((kind, body))
        position += 12 + length
    assert chunks[0][0] == b"IHDR" and chunks[-1][0] == b"IEND"
    width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", chunks[0][1])
    assert (depth, colour, interlace) == (8, 6, 0), "expected 8-bit RGBA, not interlaced"
    raw = zlib.decompress(b"".join(body for kind, body in chunks if kind == b"IDAT"))
    stride, previous, rows = width * 4, bytes(width * 4), []
    for row in range(height):
        kind, line = raw[row * (stride + 1)], bytearray(raw[row * (stride + 1) + 1:(row + 1) * (stride + 1)])
        for index in range(stride):
            if kind == 1:
                line[index] = (line[index] + (line[index - 4] if index >= 4 else 0)) % 256
            elif kind == 2:
                line[index] = (line[index] + previous[index]) % 256
            else:
                assert kind == 0, f"filter {kind} not expected"
        previous = bytes(line)
        rows.append([tuple(line[i:i + 4]) for i in range(0, stride, 4)])
    return width, height, rows

class PngBytes(unittest.TestCase):
    def test_encodes_every_pixel_as_8_bit_rgba(self):
        pixels = [[(255, 0, 0, 255), (0, 255, 0, 128), (0, 0, 255, 0)],
                  [(1, 2, 3, 4), (250, 251, 252, 253), (0, 0, 0, 255)]]

        width, height, decoded = decode_png(png_bytes(pixels))

        self.assertEqual((width, height), (3, 2))
        self.assertEqual(decoded, pixels)


if __name__ == "__main__":
    unittest.main()
