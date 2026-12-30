# Example: two spheres at different potentials {#example-two-spheres}

This example uses release 0.1 end to end: a Gmsh geometry, read as a mesh, given a material,
solved for its capacitance matrix and its field, and written to a file that ParaView or the
project's slice plot can draw. Two conducting spheres of different sizes sit 4 mm apart in air;
the larger is held at +1 V and the smaller at 0 V. Every step uses the library's public API, and
CI runs the example and checks its results on every pull request (D-173).

The files are in `examples/two-spheres/`: the geometry `two-spheres.geo` and the program
`main.cpp`.

## The problem

| | |
|---|---|
| Large sphere | radius 1 mm, centred at (−2, 0, 0) mm, held at +1 V |
| Small sphere | radius 0.5 mm, centred at (2, 0, 0) mm, held at 0 V |
| Medium | air, taken as vacuum (@f$ \varepsilon_r = 1 @f$) |
| Box | a cube of side 320 mm centred between the spheres, its walls grounded (0 V) |

The box stands in for open space: a finite mesh needs an outer boundary, and grounded walls far
from the spheres disturb the field near them only a little. The mesh is graded, with elements
0.05 mm across at the spheres growing by 0.2 mm for every mm away from them, so the large box
costs few elements, and at most 0.2 mm across anywhere in the 9 mm × 5 mm × 5 mm box around the
spheres that the picture below is cut from: 260 917 tetrahedra and 45 382 nodes. The spheres' insides aren't meshed: a
conductor's potential is the same throughout, so only its surface enters the problem.

## Running it

A normal build makes the mesh from `two-spheres.geo` with Gmsh, builds the program, and CTest runs
it, checks it, and draws the picture below:

```sh
cmake --preset clang && cmake --build --preset clang
ctest --preset clang -R TwoSpheresExample
```

By hand, from the repository root:

```sh
gmsh -3 -nt 1 -format msh41 examples/two-spheres/two-spheres.geo -o two-spheres.msh
./build/clang/examples/ets_example_two_spheres two-spheres.msh output
tools/docs/draw_two_spheres.sh output/two-spheres.vtu output/two-spheres-field.svg
```

The program prints

```
Capacitance matrix (F):
  large-sphere: 1.168e-13 -1.43181e-14
  small-sphere: -1.43181e-14 5.85149e-14
With the large sphere at +1 V and the small one at 0 V:
  charge on the large sphere (C): 1.168e-13
  charge on the small sphere (C): -1.43181e-14
  stored energy (J): 5.83998e-14
```

and writes `output/capacitance.csv` and `output/two-spheres.vtu`, which holds the potential at
every node and the electric field @f$ \mathbf E @f$ and displacement @f$ \mathbf D @f$ in every
tetrahedron. It takes about three minutes in the Debug build.

## The program

@include two-spheres/main.cpp

The steps, in the order the program takes them:

1. **Read the mesh.** `ets::readMsh` reads the `.msh` file Gmsh wrote, converting its lengths
   from mm to m. Its regions are the ones `two-spheres.geo` names: the volume `air` and the
   surfaces `large-sphere`, `small-sphere` and `box`.
2. **Assign the material.** `ets::MaterialAssignment` gives each volume region the material of
   the same name; here `ets::Material::vacuum` for the air. A static solve takes an
   `ets::OperatingPoint` at 0 Hz.
3. **The capacitance matrix.** `ets::capacitanceMatrix` solves once for each sphere at 1 V, the
   other at 0 V and the box grounded, and gives @f$ C_{ij} @f$, with
   @f$ Q_i = \sum_j C_{ij} V_j @f$ (Jackson, *Classical Electrodynamics*, 3rd ed., eq. 1.61,
   p. 43).
4. **The field.** `ets::solveElectrostatics` solves with the large sphere at +1 V and the small
   sphere and the box at 0 V, each an `ets::FixedPotential`, and returns the potential, the field,
   the stored energy and the charge on every fixed surface (`ets::ElectrostaticSolution`).
5. **Write the results.** `ets::vtuFields` turns the solution into fields for `ets::writeVtu`.

## The capacitance matrix

Two spheres in open space have exact capacitance coefficients, as series (J. Lekner,
*Electrostatics of two charged conducting spheres*, Proc. R. Soc. A 468 (2012), eqs 1.4 and 1.5,
p. 2):

@f[ C_{aa} = 4\pi\varepsilon_0\, ab\sinh U \sum_{n\ge0}\frac{1}{a\sinh nU + b\sinh (n+1)U},
    \qquad
    C_{ab} = -4\pi\varepsilon_0\,\frac{ab}{c}\sinh U\sum_{n\ge1}\frac{1}{\sinh nU}, @f]

with @f$ \cosh U = (c^2 - a^2 - b^2)/(2ab) @f$, @f$ a @f$ and @f$ b @f$ the radii, @f$ c @f$ the
distance between the centres, and @f$ C_{bb} @f$ the same as @f$ C_{aa} @f$ with @f$ a @f$ and
@f$ b @f$ exchanged. The example's matrix, in fF (@f$ 10^{-15} @f$ F):

| Entry | Example | Exact, open space | Difference |
|---|---|---|---|
| @f$ C_{aa} @f$ (large sphere) | 116.800 | 114.921 | +1.6% |
| @f$ C_{ab} = C_{ba} @f$ | −14.318 | −14.396 | 0.54% smaller in size |
| @f$ C_{bb} @f$ (small sphere) | 58.515 | 57.552 | +1.7% |

The example's values differ from the open-space ones for two reasons:

- **The box.** Grounded walls raise each sphere's self-capacitance. The pair's charges don't
  cancel (with the large sphere at +1 V both coefficients of its column are nonzero), so the far
  field falls only as @f$ 1/r @f$, and the walls' effect falls only as the box grows. For one
  sphere of radius @f$ a @f$ inside a grounded sphere of radius @f$ R @f$, the potential
  @f$ \varphi = V\,(1/r - 1/R)/(1/a - 1/R) @f$ gives @f$ C = 4\pi\varepsilon_0\, aR/(R-a) @f$, a
  fraction about @f$ a/R @f$ above the isolated sphere's. Solved again in boxes of side 80, 160
  and 320 mm, with the same grading but 0.1 mm elements at the spheres, the large sphere's
  @f$ C_{aa} @f$ fell by 0.9% and then by 0.5% of the exact value: the box's share halves as the
  side doubles, and is about 0.5% at this example's 320 mm.
- **The mesh.** First-order elements overestimate the energy of the field, and with it the
  capacitance. How fast the elements grow away from the spheres sets most of this error: growing
  by 0.3 mm per mm, it roughly doubles, and refining at the spheres alone barely changes it.
  Capping the elements at 0.2 mm around the spheres, for the picture, lowers it a little further. The validation benchmarks show how the error falls as the mesh is
  refined (@ref validation).

The diagonal is positive and the off-diagonal negative, as for any capacitance matrix, and the
matrix is symmetric to the digits printed.

With the large sphere at +1 V, its charge is @f$ C_{aa} \times 1 @f$ V = 116.80 fC. The small
sphere, at 0 V, carries @f$ C_{ba} \times 1 @f$ V = −14.32 fC: it is held at 0 V, but the large
sphere's field draws negative charge onto it. The box carries the rest, −102.48 fC, so the total
is zero. The stored energy is @f$ W = \tfrac12 \sum_i Q_i V_i = \tfrac12 \times 116.80 @f$ fC
@f$ \times @f$ 1 V = 58.40 fJ.

## The field

@image html two-spheres-field.svg "The plane z = 0 through both spheres' centres: the potential, equipotential lines every 0.1 V, and the direction of E."

The picture is a cut of the mesh at the plane @f$ z = 0 @f$, through both centres, drawn by
`tools/docs/slice_plot.py` from the `.vtu` file (`tools/docs/draw_two_spheres.sh`). The potential
is linear in each tetrahedron, so the cut is exact: the colour is the potential interpolated at
each pixel, three pixels for every point of the drawing. The grey lines are equipotentials, every
0.1 V, also marked across the colour bar. Each is straight across a cell and bends where it
crosses into the next, since the field is constant in each tetrahedron and changes direction
between them: the small wobble that remains, at most about 0.2 mm across, is the mesh's, not
smoothed away, so the lines show the library's solution as computed. The arrows, every 0.2 mm,
show the direction of @f$ \mathbf E @f$ in the plane, constant over each tetrahedron; they are all
the same length, so they show direction only.

- The equipotentials crowd around the large sphere, where the field is strongest, and spread out
  away from it: the potential falls roughly as @f$ 1/r @f$.
- The field points away from the large sphere (+1 V) everywhere, and into the small sphere (0 V)
  from every side: the small sphere's surface is at a lower potential than the air around it.
- Along the axis between the spheres the potential falls steadily from 1 V to 0 V. Beyond the
  small sphere it rises again, to about 0.11 V near x = 4 mm, before falling toward the grounded
  box: there the field is zero, with arrows on the axis pointing back toward the small sphere on
  one side of that point and out toward the box on the other. The 0.1 V line therefore closes
  around the small sphere.
- Far from both spheres the field points outward, toward the grounded box, which holds most of
  the negative charge.

## What CI checks

`tests/examples/` runs the example on every pull request (label `integration`) and checks:

- each entry of the capacitance matrix against the exact open-space value, to the error measured
  on this mesh plus 10%, as the benchmarks' per-PR checks are set (D-160 (2));
- every node on each conductor at its voltage, to @f$ 10^{-12} @f$ V, and a field in every
  tetrahedron, read back from the `.vtu` file;
- the usage message without arguments, and status 1 with the library's message for a missing
  mesh;
- that the picture draws from the run's `.vtu` file.

This is an example, not a benchmark: it shows how to use the library and keeps the numbers on this
page honest. How the solver is shown to be correct is on @ref validation.
