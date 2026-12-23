# Changelog

All notable changes to this project are recorded here. The project follows [Semantic Versioning](https://semver.org) (D-29). Every release has a **Capabilities** section listing the supported element order, physics features and validated benchmarks (NFR-11).

## [Unreleased]

### Added

- Build skeleton: CMake presets for GCC, Clang and coverage, with warnings treated as errors.
- `ets::core` library, installable as a CMake package (`find_package(ets)`), with `ets::libraryVersion()`.
- GoogleTest unit tests, clang-tidy and clang-format configuration, Doxygen API docs, and a coverage gate enforcing 100% line and branch coverage.
- Pinned CI image and dev container, and a CI workflow running the six per-push checks: `build-gcc`, `build-clang`, `unit-tests`, `coverage`, `lint`, `docs`.
- Rigorous-test workflow (`rigorous` check), runnable on demand and dispatched nightly for changed branches; GitHub Pages publishing of API docs and coverage badge data; README status badges; Renovate configuration.

- Mesh data model in `ets::core`: `Vector3`, `Region`, `Tetrahedron`, `Triangle`, and `TetrahedralMesh`, which checks every mesh invariant on construction and throws `MeshValidationError` (with a reason code, the item and its index) for the first one broken. `ets::Error` is the base of all library exceptions.
- Box mesh generator `generateBoxMesh(BoxMeshSpec)`: flat layers along a chosen axis (each with a name, thickness and cell count), 6 Kuhn tetrahedra per cell, and the six outer faces as surface regions `xmin` … `zmax`. Invalid specifications throw `InvalidArgumentError`.
- Box mesh generator: optional rigid transform (`BoxTransform`), a rotation about an axis followed by a translation, for meshes that aren't aligned with the coordinate axes.
- Box mesh generator: optional reproducible perturbation of interior nodes (`BoxPerturbation`, fraction up to 0.2 of the smallest cell edge, seeded), for meshes with irregular element shapes. Faces and layer interfaces stay flat.
- `readMsh(path, lengthScale)`: reads Gmsh `.msh` 4.1 ASCII files into a validated `TetrahedralMesh`: tetrahedra and triangles in named physical groups, coordinates scaled to metres, points and lines ignored. Errors say where in the file the problem is (`MeshFormatError`, `MeshValidationError::fileLocation()`); missing files throw `FileError`.
- `checkMeshAgainstScenario(mesh, materialNames, boundaryNames)`: checks a mesh against the names a simulation uses and reports every missing name, every name of the wrong region kind and every unused region in one `ScenarioMismatchError`, suggesting names that differ only in case. Names listed twice throw `InvalidArgumentError`.
- Region names must be valid UTF-8 with no control characters: meshes with such a name throw `MeshValidationError` (`InvalidUtf8RegionName`, `ControlCharacterInRegionName`), with the byte offset and the name's unprintable bytes shown as `\xNN`; the box generator rejects such layer names with `InvalidArgumentError`.
- `writeVtu(path, mesh, fields, encoding)`: writes a mesh and its point and cell fields (scalars or 3-vectors) to a VTK XML UnstructuredGrid (`.vtu`) file for ParaView, as ASCII text (the default) or as raw appended binary data, which is about 2.3 times smaller and loads in ParaView many times faster. Tetrahedra only; each cell's volume region is written as a gap-free `region` array, with the region names stored in the file. In ASCII every value is written in the shortest form that reads back exactly; binary copies the values' bytes. Invalid arguments (wrong extension, bad field names, component or value counts, NaN or infinite values) throw `InvalidArgumentError` before the file is touched; files that can't be opened or written throw `FileError`.
- `ets::physics`: `MaterialAssignment::regions()`, the regions of the mesh an assignment was made for.
- `ets::solvers` library and the electrostatic solver `solveElectrostatics(mesh, materials, point, conditions)`: first-order tetrahedral elements with a full (symmetric) permittivity tensor per region, every surface held at a `FixedPotential`, a sparse direct LDLᵀ solve (Eigen 5.0.1, used internally only) and a backward-error check on every solve. Invalid input throws `InvalidArgumentError` or `ScenarioMismatchError` naming what is wrong (non-zero frequency, materials made for another mesh, surfaces without a condition, non-finite or conflicting voltages, a group of regions with no fixed potential, non-symmetric εᵣ); a solve that can't be done accurately throws `SolverError`.
- `Natural` surface condition for `solveElectrostatics`: a surface on which nothing is imposed (zero normal displacement on the outer boundary, continuity across an interior surface).
- `ElectrostaticSolution` now also holds the electric field E and displacement D in every tetrahedron, and the stored energy W = ½ ∫ E · D dV.
- `vtuFields(solution)`: an electrostatic solution's potential (per node), electric field and displacement (per tetrahedron) as `VtuField`s, ready for `writeVtu`.
- Rigorous ParaView field-reading test: an electrostatic solve with an exact answer is written to ASCII and binary `.vtu`, and ParaView's own reader must return every value of the potential, field and displacement.
- `ElectrostaticSolution::surfaceCharges`: the charge on each fixed-potential surface, from the reactions at its nodes; a node shared by two fixed surfaces has its charge shared by their area around it.
- `capacitanceMatrix(mesh, materials, point, terminals, otherConditions)`: the Maxwell capacitance matrix of any number of terminals, in F, as a `CapacitanceMatrix` (terminal names and entries, with checked lookup by index or name); other fixed-potential surfaces are the 0 V reference.
- Gmsh 4.15.2 in the CI and rendering images, and build rules that mesh the validation benchmarks' checked-in `.geo` scripts at build time (`tests/validation/`, label `validation`). Configuring fails without that Gmsh unless `-DETS_BUILD_VALIDATION_TESTS=OFF` is given.
- Concentric-spheres validation benchmark: per-PR checks of the potential, field, nodal potential, charges, energy and capacitance matrix on a coarse Gmsh mesh, and a rigorous refinement study requiring second-order convergence of the potential and capacitance and first-order convergence of the field. The CMake option `ETS_RIGOROUS_TESTS` registers the refinement studies. `docs/validation.md` explains every check.

### Capabilities

- Element order: first-order (linear) tetrahedra.
- Electrostatic potential, with E, D, stored energy, surface charges and the capacitance matrix, for fixed-potential and natural surfaces; verified by the patch test (a linear potential, and its field, displacement and energy, reproduced to rounding error on rotated, irregular meshes with anisotropic and layered permittivity) and validated on concentric spheres (curved Gmsh meshes; second-order convergence of the potential and capacitance, first-order of the field). The remaining analytical benchmarks come later in milestone 3.
