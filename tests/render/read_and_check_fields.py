"""ParaView field-reading test (D-155): read a .vtu file written by ets_write_fields
with ParaView and check every field value against the exact solution.

Run with pvbatch, in the rendering image (D-117)::

    pvbatch read_and_check_fields.py <fields.vtu>

The file is opened with ParaView's own XML UnstructuredGrid reader, the reader the
ParaView GUI uses, and its output is fetched as a VTK data set. The test then checks:

- the node and tetrahedron counts of the mesh;
- that ``potential`` is a 1-component point array, ``electricField`` and
  ``displacement`` 3-component cell arrays;
- every value against the exact solution of the patch test written by
  ets_write_fields (see WriteFieldsMain.cpp, which states the same problem):
  a slab of thickness L = 3 mm, rotated and shifted so its normal n has three
  non-zero components, with φ = 1.5 V − (2 V) h / L at each node, where h is the
  node's height along n (from its position as ParaView read it), and E = (2 V / L) n
  and D = 5 ε₀ E in every tetrahedron.

This catches a file the library writes and reads back consistently but ParaView
reads differently, which the library's own round-trip tests can't.

Prints ``FIELD READ CHECK PASSED`` on success; CTest checks for that line.
"""

import argparse
import ctypes
import os
import sys
from pathlib import Path

import numpy
from vtkmodules.util.numpy_support import vtk_to_numpy

# The mesh made by ets_write_fields: 3 × 3 × 4 cells of 6 tetrahedra, (3 + 1)(3 + 1)(4 + 1) nodes.
NODE_COUNT = 80
TETRAHEDRON_COUNT = 216
# The problem solved by ets_write_fields.
BOTTOM_VOLTAGE = 1.5  # V, on the bottom plate (h = 0)
TOP_VOLTAGE = -0.5  # V, on the top plate (h = THICKNESS)
THICKNESS = 0.003  # m
NORMAL_PERMITTIVITY = 5.0  # εᵣ's principal value along the slab normal n
AXIS = numpy.array([1.0, 2.0, 2.0]) / 3.0  # the slab's rotation axis, a unit vector
ANGLE = 0.7  # rad, the slab's rotation angle
SHIFT = numpy.array([0.02, -0.01, 0.005])  # m, the slab's translation after the rotation
VACUUM_PERMITTIVITY = 8.8541878188e-12  # ε₀ in F/m, CODATA 2022 [from memory]
# Tolerances, as in the library's unit tests (ElectrostaticSolverTest.cpp): only rounding
# separates first-order elements from this linear solution. The largest differences measured
# there are 1.6e-15 V for φ and 1.5e-15 of |E| for E and D; ParaView must read the values exactly
# (ASCII is written in round-trip form and binary is copied, D-113, D-114).
POTENTIAL_TOLERANCE = 1e-12  # V
FIELD_RELATIVE_TOLERANCE = 1e-12  # of the exact field's magnitude


def slab_normal():
    """Returns n = R e_z for the rotation R by ANGLE about AXIS (Rodrigues' formula)."""
    k = AXIS
    cross = numpy.array([[0.0, -k[2], k[1]], [k[2], 0.0, -k[0]], [-k[1], k[0], 0.0]])
    rotation = numpy.eye(3) + numpy.sin(ANGLE) * cross + (1.0 - numpy.cos(ANGLE)) * cross @ cross
    return rotation[:, 2]


def read_with_paraview(path):
    """Opens `path` with ParaView's XML UnstructuredGrid reader and returns its output."""
    from paraview import servermanager
    from paraview.simple import XMLUnstructuredGridReader

    reader = XMLUnstructuredGridReader(FileName=[str(path)])
    reader.UpdatePipeline()
    return servermanager.Fetch(reader)


def array_problems(attributes, name, components, kind):
    """Returns the array called `name` in `attributes` (point or cell data, called `kind`)
    as a numpy array, and a list of problems with it."""
    array = attributes.GetArray(name)
    if array is None:
        names = [attributes.GetArrayName(i) for i in range(attributes.GetNumberOfArrays())]
        return None, [f"no {kind} array {name!r} (found {names})"]
    if array.GetNumberOfComponents() != components:
        return None, [f"{kind} array {name!r} has {array.GetNumberOfComponents()} components, "
                      f"expected {components}"]
    return vtk_to_numpy(array).astype(numpy.float64), []


def vector_problems(values, expected, name):
    """Returns a list of problems: rows of `values` further than the tolerance from `expected`."""
    tolerance = FIELD_RELATIVE_TOLERANCE * numpy.linalg.norm(expected)
    error = numpy.abs(values.reshape(-1, 3) - expected).max(axis=1)
    bad = numpy.flatnonzero(error > tolerance)
    print(f"{name}: largest difference {error.max():.3g} (tolerance {tolerance:.3g})")
    if bad.size == 0:
        return []
    first = bad[0]
    return [f"{name} differs in {bad.size} tetrahedra, first {first}: "
            f"{values.reshape(-1, 3)[first].tolist()} instead of {expected.tolist()}"]


def check(grid):
    """Returns a list of problems with `grid`, the data set read from the file."""
    problems = []
    normal = slab_normal()
    if grid.GetNumberOfPoints() != NODE_COUNT or grid.GetNumberOfCells() != TETRAHEDRON_COUNT:
        return [f"{grid.GetNumberOfPoints()} nodes and {grid.GetNumberOfCells()} cells, "
                f"expected {NODE_COUNT} and {TETRAHEDRON_COUNT}"]

    potential, found = array_problems(grid.GetPointData(), "potential", 1, "point")
    problems += found
    if potential is not None:
        positions = vtk_to_numpy(grid.GetPoints().GetData()).astype(numpy.float64)
        heights = (positions - SHIFT) @ normal
        exact = BOTTOM_VOLTAGE + (TOP_VOLTAGE - BOTTOM_VOLTAGE) * heights / THICKNESS
        error = numpy.abs(potential - exact)
        print(f"potential: largest difference {error.max():.3g} V "
              f"(tolerance {POTENTIAL_TOLERANCE:.3g} V)")
        bad = numpy.flatnonzero(error > POTENTIAL_TOLERANCE)
        if bad.size:
            problems.append(f"potential differs at {bad.size} nodes, first {bad[0]}: "
                            f"{float(potential[bad[0]])!r} V instead of {float(exact[bad[0]])!r} V")

    exact_field = (BOTTOM_VOLTAGE - TOP_VOLTAGE) / THICKNESS * normal  # E = −∇φ, V/m
    exact_displacement = VACUUM_PERMITTIVITY * NORMAL_PERMITTIVITY * exact_field  # C/m²
    for name, exact in (("electricField", exact_field), ("displacement", exact_displacement)):
        values, found = array_problems(grid.GetCellData(), name, 3, "cell")
        problems += found
        if values is not None:
            problems += vector_problems(values, exact, name)
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("file", type=Path)
    arguments = parser.parse_args()
    problems = check(read_with_paraview(arguments.file))
    if problems:
        print(f"FIELD READ CHECK FAILED for {arguments.file}: " + "; ".join(problems))
        return 1
    print(f"FIELD READ CHECK PASSED for {arguments.file}")
    return 0


if __name__ == "__main__":
    status = main()
    # Leave with os._exit, as render_and_compare.py does (D-145): a normal exit runs ParaView's
    # C++ global destructors, which in CI sometimes hung pvbatch after the result was printed.
    # Flush Python's streams and the C library's first, which os._exit would otherwise discard.
    sys.stdout.flush()
    sys.stderr.flush()
    ctypes.CDLL(None).fflush(None)
    os._exit(status)
