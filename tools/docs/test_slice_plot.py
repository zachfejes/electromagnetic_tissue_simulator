"""Tests for slice_plot.py. Run with: python3 -m unittest discover -s tools/docs"""

import unittest

from slice_plot import cut_tetrahedron, read_vtu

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


# A tetrahedron with corners at heights 0, 1, 2 and 4, and values that are not linear in z, so
# each cut point's value depends on which edge it is on. Cuts at z = 0.5 and z = 1.5 fall at
# binary fractions of each edge, so the expected points are exact.
CORNERS = [(0.0, 0.0, 0.0), (1.0, 0.0, 1.0), (0.0, 1.0, 2.0), (1.0, 1.0, 4.0)]
VALUES = [10.0, 20.0, 40.0, 80.0]


class CutTetrahedronMissing(unittest.TestCase):
    def test_gives_nothing_for_a_plane_that_misses_it_or_only_touches_it(self):
        # Corners at the plane's height count as above it, so a corner touching the plane from
        # above cuts nothing, and a face lying in the plane belongs to the tetrahedron below.
        for name, z in [("below every corner", -0.5), ("above every corner", 4.5),
                        ("touching the lowest corner", 0.0)]:
            with self.subTest(name):
                self.assertEqual(cut_tetrahedron(CORNERS, VALUES, z), [])



class CutTetrahedronTriangle(unittest.TestCase):
    def test_cuts_a_triangle_when_one_corner_is_below_the_plane(self):
        # The plane z = 0.5 crosses the three edges from the lowest corner, at 1/2, 1/4 and 1/8
        # of their length.
        expected = [((0.5, 0.0), 15.0), ((0.0, 0.25), 17.5), ((0.125, 0.125), 18.75)]

        polygon = cut_tetrahedron(CORNERS, VALUES, 0.5)

        self.assertCountEqual(polygon, expected)


if __name__ == "__main__":
    unittest.main()
