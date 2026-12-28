# ets

ets is a C++20 library for electromagnetic field simulation with the finite element method.
The [project document](PROJECT.md) gives the scope, the requirements (FR-…, NFR-…) and the
design decisions (D-…) that the API documentation cites.

## An example

@ref example-two-spheres walks through a complete program: two spheres at different potentials,
from a Gmsh geometry to their capacitance matrix and a picture of their field.

## Entry points

`ets::core` (link `ets::core`; headers under `ets/core/`) handles meshes:

- **Meshes.** `ets::TetrahedralMesh` is an immutable first-order tetrahedral mesh with named
  volume and surface regions; its constructor checks every invariant.
- **Reading.** `ets::readMsh` reads an ASCII Gmsh `.msh` 4.1 file, with an optional length
  scale to convert to metres.
- **Generating.** `ets::generateBoxMesh` builds a layered box from an `ets::BoxMeshSpec`,
  optionally rotated, translated and perturbed, for tests and simple models.
- **Checking.** `ets::checkMeshAgainstScenario` checks that a mesh's regions are exactly the
  materials and boundaries a scenario names.
- **Writing.** `ets::writeVtu` writes a mesh and `ets::VtuField` arrays (scalars, vectors or
  3 × 3 tensors) to a `.vtu` file for ParaView, as ASCII or raw binary (`ets::VtuEncoding`).
- **Version.** `ets::libraryVersion` returns the library's version.

`ets::physics` (link `ets::physics`; headers under `ets/physics/`) holds material properties:

- **Tensors.** `ets::Tensor3` is a general 3 × 3 property tensor, with checks for symmetry and
  for positive (semi)definiteness of its symmetric part.
- **Materials.** `ets::Material` names a material and gives its conductivity, relative
  permittivity and relative permeability, each an `ets::PropertyModel`: a constant, a formula of
  frequency and temperature, or an `ets::PropertyTable` interpolated over frequency, temperature
  or both, optionally with a separate static value for 0 Hz (`PropertyModel::withStatic`).
  `Material::evaluate` returns `ets::MaterialProperties` at one frequency and temperature,
  checking that every value is finite and passive and that tables cover the point.
  `Material::vacuum` is the built-in vacuum (or air) material.
- **Assigning materials to a mesh.** `ets::MaterialAssignment` fills each volume region of a mesh
  with the material of the same name, reporting every mismatch at once in an
  `ets::ScenarioMismatchError`. Its `evaluate` gives every region's properties at an
  `ets::OperatingPoint`: a frequency, a default temperature and optional per-region temperatures.

`ets::solvers` (link `ets::solvers`; headers under `ets/solvers/`) holds the field solvers:

- **Electrostatics.** `ets::solveElectrostatics` solves
  @f$ -\nabla \cdot (\varepsilon_0 \varepsilon_r \nabla \varphi) = 0 @f$ with first-order
  tetrahedra for the potential at every node, and the field, displacement, stored energy and
  charge on each fixed surface (`ets::ElectrostaticSolution`), given a
  `ets::MaterialAssignment`, a static `ets::OperatingPoint` and an `ets::SurfaceCondition`
  (`ets::FixedPotential` or `ets::Natural`) for every surface region. It rejects invalid or inconsistent input
  before solving, and throws `ets::SolverError` if the linear solve fails or its backward error
  exceeds @f$ 10^{-10} @f$. `ets::capacitanceMatrix` gives the Maxwell capacitance matrix of a set of terminals
  (`ets::CapacitanceMatrix`), and `ets::vtuFields` turns a solution into fields for `ets::writeVtu`.

## Units

Every quantity is in SI units: lengths and coordinates in metres, angles in radians. Each
parameter and return value states its unit.

## Errors

Every exception the library throws derives from `ets::Error`, a `std::runtime_error`. Catch a
derived class for a specific kind:

| Exception | Thrown when |
|---|---|
| `ets::InvalidArgumentError` | An argument is invalid; the message names the field, e.g. `fields[2].name`. |
| `ets::FileError` | A file can't be opened, read or written; the message names the path and the reason. |
| `ets::MeshFormatError` | A `.msh` file is malformed; `fileLocation()` gives the path and line. |
| `ets::MeshValidationError` | A mesh breaks an invariant; `reason()`, `item()` and `index()` say which, and for a mesh read from a file `fileLocation()` says where. |
| `ets::ScenarioMismatchError` | A mesh and a scenario don't match; every mismatch is listed. |

Every physics component documents the equations it implements and how the code relates to them.

## How the results are checked

@ref validation explains how the solver is checked against problems with exact solutions, which
error measures and convergence rates are required, and why each check and benchmark is there.
@ref careful-nesting explains how the refinement studies' meshes are made, why, and how to make
meshes for your own convergence study.
