"""Checks the two-sphere example's output (D-173).

Run by CTest after the example, with ETS_EXAMPLE_OUTPUT naming its output directory and
ETS_EXAMPLE_PROGRAM the example program. The exact values are written here from the formulas,
sharing nothing with the library.
"""

import csv
import math
import os
import subprocess
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "docs"))
from slice_plot import read_vtu  # noqa: E402 (after the path it is found on)

OUTPUT = Path(os.environ.get("ETS_EXAMPLE_OUTPUT", "."))
PROGRAM = os.environ.get("ETS_EXAMPLE_PROGRAM", "ets_example_two_spheres")

# The geometry of examples/two-spheres/two-spheres.geo, in m: the spheres' centres are on the x
# axis, either side of the origin, and the box's faces are BOX_SIDE / 2 from it.
LARGE_RADIUS, SMALL_RADIUS, CENTRE_SEPARATION, BOX_SIDE = 1.0e-3, 0.5e-3, 4.0e-3, 0.32
LARGE_CENTRE, SMALL_CENTRE = (-CENTRE_SEPARATION / 2, 0.0, 0.0), (CENTRE_SEPARATION / 2, 0.0, 0.0)
# ε₀, in F/m (CODATA 2022).
VACUUM_PERMITTIVITY = 8.8541878188e-12


def exact_capacitance_matrix():
    """The capacitance coefficients of two spheres in open space, in F (Lekner, Proc. R. Soc. A
    468 (2012), eqs 1.4 and 1.5, p. 2, in Gaussian units, times 4π ε₀ for SI):

        C_aa = a b sinh U Σ_{n≥0} [a sinh nU + b sinh (n+1)U]⁻¹,
        C_ab = −(a b / c) sinh U Σ_{n≥1} [sinh nU]⁻¹,     cosh U = (c² − a² − b²) / (2 a b),

    and C_bb is C_aa with a and b exchanged. The terms fall as e^(−nU), with U = acosh 15.75
    ≈ 3.4 here, so 60 terms are far below rounding."""
    a, b, c = LARGE_RADIUS, SMALL_RADIUS, CENTRE_SEPARATION
    u = math.acosh((c * c - a * a - b * b) / (2 * a * b))
    gaussian = 4 * math.pi * VACUUM_PERMITTIVITY
    large = sum(1 / (a * math.sinh(n * u) + b * math.sinh((n + 1) * u)) for n in range(60))
    small = sum(1 / (b * math.sinh(n * u) + a * math.sinh((n + 1) * u)) for n in range(60))
    mutual = sum(1 / math.sinh(n * u) for n in range(1, 60))
    return {("large-sphere", "large-sphere"): gaussian * a * b * math.sinh(u) * large,
            ("small-sphere", "small-sphere"): gaussian * a * b * math.sinh(u) * small,
            ("large-sphere", "small-sphere"): -gaussian * (a * b / c) * math.sinh(u) * mutual,
            ("small-sphere", "large-sphere"): -gaussian * (a * b / c) * math.sinh(u) * mutual}


# Each entry's largest relative error from the exact open-space value: the error measured on the
# pinned mesh plus 10% of it (as D-160 (2) sets for the benchmarks' per-PR checks). The box's
# grounded walls raise each sphere's self-capacitance by about 0.5% (the pair has a net charge, so
# its far field falls as 1/r), and the mesh's first-order elements overestimate the energy; the
# mutual term lands closer, the effects partly cancelling. Measured on 2026-12-29: C_aa 1.894%
# high, C_ab and C_ba 0.108% high in size, C_bb 2.036% high.
TOLERANCES = {("large-sphere", "large-sphere"): 0.0209, ("large-sphere", "small-sphere"): 0.00119,
              ("small-sphere", "large-sphere"): 0.00119, ("small-sphere", "small-sphere"): 0.0224}


def read_matrix(path):
    """The capacitance matrix in the example's CSV file, by (row, column) terminal names."""
    rows = [row for row in csv.reader(path.read_text().splitlines()) if row and row[0][0] != "#"]
    columns = rows[0][1:]
    return {(row[0], column): float(value) for row in rows[1:]
            for column, value in zip(columns, row[1:])}


class TwoSpheresCapacitance(unittest.TestCase):
    def test_each_entry_is_within_its_tolerance_of_the_exact_open_space_value(self):
        exact = exact_capacitance_matrix()

        matrix = read_matrix(OUTPUT / "capacitance.csv")

        self.assertEqual(sorted(matrix), sorted(exact))
        for entry, value in matrix.items():
            with self.subTest(entry):
                error = abs(value - exact[entry]) / abs(exact[entry])
                self.assertLessEqual(error, TOLERANCES[entry], f"{value:.6e} against {exact[entry]:.6e}")



class TwoSpheresField(unittest.TestCase):
    def test_holds_each_conductor_at_its_voltage_with_a_field_in_every_tetrahedron(self):
        # The large sphere at +1 V; the small sphere and the box at 0 V. Gmsh puts a surface's
        # nodes on it to rounding, so 1e-9 m (1e-6 of the small radius) picks them out.
        surfaces = {"large sphere": (lambda point: on_sphere(point, LARGE_CENTRE, LARGE_RADIUS), 1.0),
                    "small sphere": (lambda point: on_sphere(point, SMALL_CENTRE, SMALL_RADIUS), 0.0),
                    "box": (lambda point: max(map(abs, point)) > BOX_SIDE / 2 - 1e-9, 0.0)}

        vtu = OUTPUT / "two-spheres.vtu"
        self.assertTrue(vtu.exists(), f"{vtu} was not written")
        grid = read_vtu(vtu.read_text())

        self.assertEqual(len(grid.cell_data["electricField"]), len(grid.tetrahedra))
        for name, (on_surface, voltage) in surfaces.items():
            with self.subTest(name):
                values = [value for point, (value,) in zip(grid.points, grid.point_data["potential"])
                          if on_surface(point)]
                self.assertGreater(len(values), 0)
                self.assertLess(max(abs(value - voltage) for value in values), 1e-12)



class TwoSpheresUsage(unittest.TestCase):
    def test_prints_its_usage_and_fails_without_its_two_arguments(self):
        expected_usage = "usage: ets_example_two_spheres MESH.msh OUTPUT_DIRECTORY"

        result = subprocess.run([PROGRAM], capture_output=True, text=True, check=False)

        self.assertEqual(result.returncode, 2)
        self.assertIn(expected_usage, result.stderr)


    def test_reports_a_library_error_and_fails(self):
        # The library throws for a mesh file that doesn't exist; the program reports it and
        # exits with status 1 rather than aborting.
        missing = OUTPUT / "no-such-mesh.msh"

        result = subprocess.run([PROGRAM, str(missing), str(OUTPUT / "unused")],
                                capture_output=True, text=True, check=False)

        self.assertEqual(result.returncode, 1)
        self.assertIn("ets_example_two_spheres: ", result.stderr)
        self.assertIn("no-such-mesh.msh", result.stderr)


def on_sphere(point, centre, radius):
    return abs(math.dist(point, centre) - radius) < 1e-9


if __name__ == "__main__":
    unittest.main()
