# Electromagnetic Tissue Simulator — Project Plan

## Goals

- **G1. A reusable research library.** The primary product is a library of reusable, tested, well-documented and accurate methods, classes and functions for electromagnetic simulation, used from code. Results must be accurate and reproducible enough to compare against measurements or published work.
- **G2. Usable by others.** Other projects can include the library and use it for their own electromagnetic calculations.
- **G3. Physics core separate from the simulator.** The core math and physics libraries are distinct from the simulator built on them, and do not depend on it.
- **G4. Interactive tools come later.** A viewer or interactive app may be built on top of the library later, but it is not part of the initial scope and must not shape the core design.

## Scope

### In scope

Requirements are numbered so tests, issues and PRs can refer to them. Each will be refined into testable acceptance criteria as the design settles.

**Functional requirements**

- **FR-1. Conductor materials.** A simulation can contain conductors made of different materials, each with its own electrical properties.
- **FR-2. Surrounding media.** A simulation can specify the materials around the conductor(s), each with its own electrical and magnetic properties.
- **FR-3. Steady-state electric fields.** The library computes the electric field for steady-state (static) sources.
- **FR-4. Steady-state magnetic fields.** The library computes the magnetic field for steady-state (DC) currents.
- **FR-5. Dynamic fields.** The library computes electric and magnetic fields driven by time-varying circuits, using a low-frequency (quasi-static), time-harmonic formulation (see D-2), including:
  - **FR-5.1** at points throughout one period of a set frequency;
  - **FR-5.2** across a frequency sweep;
  - **FR-5.3** driven by a prescribed voltage or current at conductor terminals, or by coils defined as a wire path carrying a current or as a wound region with a current density.
- **FR-6. Material boundaries.** Fields are modelled correctly across boundaries between different materials.
- **FR-7. Conductor geometry.** Users can specify the 3D geometry of a simulation:
  - **FR-7.1** by building it in code from primitives (e.g. wires, loops, boxes, cylinders) and combinations of them;
  - **FR-7.2** by importing an existing mesh (see FR-11).
- **FR-8. Variable material properties.** A material's electrical and magnetic properties can vary with frequency and with temperature:
  - **FR-8.1** materials can be isotropic or anisotropic (a property tensor), and are linear;
  - **FR-8.2** dependence on frequency and temperature can be given as a formula or as tabulated data with interpolation;
  - **FR-8.3** temperature is an input, either a single value or a value per region; it is not computed.
- **FR-9. Command-line simulator.** A command-line tool reads a scenario file (geometry, materials, sources, frequencies) and writes field results in a standard format viewable in ParaView (e.g. VTK).
- **FR-10. Derived quantities.** Besides E, B, H and current density J, the library computes resistance, inductance, capacitance, impedance across a frequency sweep, and power loss density.
- **FR-11. Mesh import.** The library reads Gmsh `.msh` version 4.1 files (D-21):
  - **FR-11.1** in ASCII encoding; binary files are rejected with an error saying to save the mesh as ASCII (D-53, D-90, D-112);
  - **FR-11.2** with 4-node tetrahedra as volume elements and 3-node triangles as surface elements; point and line elements are ignored; any other element type is rejected with an error naming it (D-54);
  - **FR-11.3** requiring the `$MeshFormat`, `$PhysicalNames`, `$Entities`, `$Nodes` and `$Elements` sections, skipping sections it doesn't recognise, and rejecting partitioned meshes and periodic links (D-55);
  - **FR-11.4** multiplying every coordinate by a length scale given by the caller (default 1.0, meaning the file is in metres), so all stored coordinates are in metres (D-56);
  - **FR-11.5** rejecting any tetrahedron with negative volume, and any with zero or near-zero volume, judged by shape: volume divided by the cube of the root-mean-square edge length below 10⁻⁸ (D-57, D-68);
  - **FR-11.6** reporting malformed files with the file path and the line number, and rule violations with the group or element concerned (D-58);
  - **FR-11.7** enforcing the group rules: every physical group is named; names are unique across volumes and surfaces; every tetrahedron belongs to exactly one volume group; no triangle belongs to more than one surface group; triangles in no surface group are ignored (D-63).
- **FR-12. Results output.** The library writes meshes and fields to VTK XML UnstructuredGrid files (`.vtu`) readable by ParaView (D-26, D-59):
  - **FR-12.1** point data and cell data, each a scalar or a 3-vector, stored as 64-bit floating point (`Float64`, C++ `double`);
  - **FR-12.2** each cell's region, written as an index into a list of region names stored in the file;
  - **FR-12.3** complex fields as two arrays, `<name>_re` and `<name>_im` (until complex results arrive in milestone 6, a naming convention: callers pass the two parts as two fields);
  - **FR-12.4** in ASCII encoding, with every value written with enough digits to read back exactly, and in binary encoding (raw appended, uncompressed; D-113);
  - **FR-12.5** rejecting a field whose value count doesn't match its location and component count, and overwriting an existing output file (D-67).
- **FR-13. Mesh–scenario check.** Given the material names and the terminal and boundary names a simulation uses, the library reports, in one `ScenarioMismatchError`, every name the mesh lacks, every name that matches a region of the wrong kind, and every mesh region nothing uses, surfaces included (D-35, D-64, D-92 to D-97).
- **FR-14. Built-in mesh generator.** The library generates tetrahedral meshes of an axis-aligned box made of one or more flat layers stacked along a chosen axis; each layer has a name, thickness and cell count, and becomes a volume region. Each cell is split into 6 positively oriented tetrahedra, and the six outer faces are named surface groups `xmin` … `zmax` (D-42, D-65, D-79, D-80, D-85). It can also rotate and translate the box (D-81), and move interior nodes randomly with a fixed seed without creating inside-out elements (D-69, D-82). Invalid specifications throw `InvalidArgumentError` (D-83).

**Non-functional requirements**

- **NFR-1. Language.** The library is implemented in C++, for computational speed and efficiency.
- **NFR-2. Consumable as a dependency.** Other projects can add the library as a dependency and call it.
- **NFR-3. Layering.** The core math and physics code is a separate library from the simulator, with no dependency from the core on the simulator.
- **NFR-4. Test-driven development.** All code is developed test-first, following the project's TDD and testing skills.
- **NFR-5. Documentation.** Every public class and function is documented, and the documentation explains the physics behind the code, not only what it does:
  - **NFR-5.1** API docs are generated with Doxygen, and CI fails if any public item is undocumented;
  - **NFR-5.2** physics code states the governing equations it implements (written in LaTeX, rendered by Doxygen) and how the code relates to them.
- **NFR-6. Merge gates.** A pull request can merge to `main` only when CI shows:
  - **NFR-6.1** 100% line coverage;
  - **NFR-6.2** 100% branch coverage;
  - **NFR-6.3** no lint issues;
  - **NFR-6.4** a build that compiles without issues.
- **NFR-7. Verified accuracy.** Every physics feature is tested against known analytical solutions, each with a stated error tolerance and a check that the error shrinks as the mesh is refined.
- **NFR-8. License.** The library is released under the Apache-2.0 license.
- **NFR-9. Units.** The API uses SI units throughout, stored as `double`, with the unit documented on every parameter and return value.
- **NFR-10. Problem size.** v1 handles problems of up to about one million unknowns on a single workstation, solved in minutes using multiple CPU threads. A benchmark suite tracks performance over time.
- **NFR-11. Capabilities in release notes.** Every release states the element order(s) it supports, along with its other solver capabilities.
- **NFR-12. Mesh read speed.** Reading a mesh takes at most 10 s per million tetrahedra, on a standard GitHub-hosted Linux runner (D-61, D-112). Measured by the benchmark suite from milestone 9; until then there is no automated check, only the measurement recorded under D-112.

### Out of scope

These are out of scope for v1. Most are listed under [Future ideas](#future-ideas).

- Biological tissue material libraries and tissue-specific models (the eventual goal, but after the general library).
- Full-wave electromagnetics (radiation, wave propagation) and time-domain transient solves.
- 2D and rotationally symmetric solvers.
- A graphical interface or interactive viewer.
- Python bindings.
- Writing our own mesher or general-purpose linear algebra.
- Nonlinear materials (e.g. saturating iron cores).
- Computing temperature (coupled electro-thermal or bioheat simulation).
- Lumped circuit elements (resistors, capacitors, inductors) coupled to the field model.
- Higher-order (curved) finite elements.

## Decisions

| # | Decision | Why |
|---|---|---|
| D-1 | v1 is a general-purpose EM library; biological tissue comes later. | A general, reusable core is the foundation tissue modelling needs. |
| D-2 | Dynamic fields use a low-frequency (quasi-static), time-harmonic formulation. | Covers eddy currents, inductive coupling and skin effect, and gives single-frequency and sweep results directly. Full-wave and transient solves come later. |
| D-3 | Problems are solved in full 3D from the start. | Realistic conductor geometry needs 3D. |
| D-4 | Geometry can be built in code or imported as a mesh; meshing uses an existing tool. | Writing a mesher is a large, separate project. |
| D-5 | The simulator is a command-line tool reading scenario files and writing VTK output. | Fits a scripted research workflow; a GUI waits until later (G4). |
| D-6 | Third-party libraries may be used for generic parts, but each must be recommended, described and approved by the project owner before use. Approved libraries are listed under [Approved dependencies](#approved-dependencies). | Avoids reinventing proven code while keeping dependencies deliberate. |
| D-7 | Coverage is measured with Clang source-based coverage (llvm-cov). The project's coverage gate script (`tools/coverage/coverage_gate.py`) applies exclusions marked in the source with `ETS_COVERAGE_EXCLUDE_LINE: <reason>` or an `ETS_COVERAGE_EXCLUDE_START: <reason>` … `ETS_COVERAGE_EXCLUDE_STOP` block to llvm-cov's data, and fails the job if a marker has no reason or covers code the tests reach. Each exclusion is listed in the job log and justified in the PR. grcov was approved for this, then dropped: in milestone 0, grcov 0.10.8 reported every branch as taken for Clang source-based data. | gcov counts compiler-generated exception branches, which makes 100% branch coverage unreachable; llvm-cov itself has no in-source exclusion markers, and grcov's branch counts were wrong. |
| D-8 | "Compiles without issues" means zero warnings, with a strict warning set treated as errors. CI builds on Linux with GCC and Clang; macOS and Windows come later. | Two compilers catch portability problems early; Linux keeps CI cheap. |
| D-9 | Linting is clang-tidy plus clang-format, each with a config committed to the repo. | Standard C++ tools that run well in CI. |
| D-10 | C++20 and CMake; the library is published as a CMake package. Package-manager listings (vcpkg, Conan) come later. | Modern, well-supported, and what other C++ projects expect. |
| D-11 | Accuracy is proven against analytical solutions with stated tolerances and mesh-convergence checks (NFR-7). | Makes "accurate" testable. |
| D-12 | Apache-2.0 license. | Permissive, with an explicit patent grant. |
| D-13 | No Python bindings in v1, but the C++ API is designed so they are easy to add. | Keeps v1 focused without closing the door. |
| D-14 | The finite element method (FEM) on tetrahedral meshes: nodal elements for electrostatics and steady current flow, edge (Nédélec) elements for magnetostatics and eddy currents. | Handles mixed materials, material boundaries (FR-6) and arbitrary 3D geometry. Integral methods are weak with many materials; FDTD is full-wave and time-domain. |
| D-15 | v1 uses first-order elements; interfaces leave room for higher orders. Each release notes the supported order (NFR-11). | Simplest to get correct and to cover fully with tests. |
| D-16 | Temperature is an input in v1, not computed. | Coupled heating is a separate solver. |
| D-17 | Materials are linear, isotropic or anisotropic; frequency and temperature dependence is a formula or interpolated table. | Anisotropy is needed for tissue and cheap to support early; nonlinear materials need an iterative outer loop. |
| D-18 | v1 sources are prescribed terminal voltages or currents and coils (wire path or wound region). | Covers most low-frequency cases; lumped-circuit coupling is a large extra feature. |
| D-19 | The library computes derived quantities (R, L, C, impedance, power loss density) as well as fields. | Usually what a researcher wants, and several have analytical benchmarks. |
| D-20 | SI units, `double`, documented per parameter; no units library. | Avoids a dependency and compile-time cost. |
| D-21 | Gmsh is used only as a separate tool. The library reads `.msh` v4.1 files itself and never links Gmsh. | Gmsh is GPL; linking it would conflict with Apache-2.0 (D-12). |
| D-22 | Target: up to about one million unknowns on one workstation, in minutes, multithreaded, with a benchmark suite (NFR-10). | Realistic coils and layered geometries without a cluster; sets the linear-solver requirements. |
| D-23 | API docs are generated with Doxygen; undocumented public items fail CI; physics code documents its governing equations (NFR-5). | Keeps "documented" from slipping, and explains why the code does what it does. |
| D-24 | C++ namespace `ets`; CMake targets `ets::core`, `ets::physics`, `ets::solvers`; command-line tool `ets-sim`. | Short and consistent. |
| D-25 | Scenario files are TOML. | Comments and forgiving hand-editing; scenarios are mostly written by hand. |
| D-26 | VTK output (`.vtu`) is written by our own code, not the VTK library. | A few hundred testable lines instead of a huge dependency. |
| D-27 | CPU multithreading uses OpenMP. The linear-solver and assembly back ends sit behind interfaces, and the public API does not expose Eigen or OpenMP types. | No extra dependency; the interfaces keep a GPU back end possible later. |
| D-28 | Dependencies: use an installed copy if found, otherwise download a pinned version with CMake FetchContent. | Consumers can supply their own copies; a fresh clone builds with no setup. |
| D-29 | Semantic Versioning, with a `CHANGELOG.md` whose every release has a Capabilities section (element order, physics features, validated benchmarks). | Signals breaking changes to library users and satisfies NFR-11. |
| D-30 | Doxygen docs, with equations rendered by MathJax, are published to GitHub Pages from `main`. | Equations are far easier to read rendered. |
| D-31 | One short-lived branch per change (`feat/`, `fix/`, `docs/`, `chore/`), merged through a PR. Amended by D-99, which replaced squash merging with merge commits. | Small, reviewable changes. |
| D-32 | v1 starts with Eigen's built-in solvers (direct for small problems; preconditioned CG or BiCGSTAB for larger ones). Benchmarks measure progress toward NFR-10; a dedicated preconditioner (likely hypre's AMS) is proposed for approval only if the numbers call for it. | Start simple and measure before adding a dependency. |
| D-33 | Magnetostatics and eddy currents use the A–V formulation (A on edges, V on conductor nodes) with a tree–cotree gauge. | Uniform treatment of any geometry, including coils with holes; the gauge keeps the system well-posed. |
| D-34 | Open space is truncated with an air box and simple boundary conditions on its outer surface; a test shows the error falling as the box grows. | Simple, standard and testable; better open-boundary methods come later. |
| D-35 | Gmsh physical group names link meshes to scenarios: volume groups name materials, surface groups name terminals and boundaries. Unnamed or unused groups are rejected with a clear error. | Readable meshes and scenarios; mismatches are caught before an expensive solve. |
| D-36 | The public API throws exceptions for invalid input, with a message saying what is wrong and where. Inner numerical code assumes valid input and uses debug-build assertions. | Idiomatic C++; every `throw` is a branch the tests must cover. |
| D-37 | Repository layout as under [Architecture](#architecture). | Public headers separate from implementation; unit and validation tests separately runnable. |
| D-38 | All unit and validation tests run on every PR and count toward coverage; validation uses coarse meshes. The rigorous tests (full mesh-refinement studies and performance benchmarks) run nightly and on demand, and must pass before merging (D-50, D-51). | Every PR proves accuracy cheaply on each push; the expensive checks run when needed. |
| D-39 | CI runs in a pinned Docker image with GCC 13+, Clang 17+ and matching clang-tidy, clang-format and llvm-cov; the same image is available as a dev container. | A PR can't fail because a runner changed; local results match CI. |
| D-40 | Naming: `PascalCase` types, `camelCase` functions and variables, trailing underscore for private members (`value_`), `SCREAMING_CASE` for constants. clang-format uses LLVM style with a 100-column limit. Both are enforced by tooling. | Machine-checked, so style never comes up in review. A trailing underscore can never collide with names the C++ standard reserves. |
| D-41 | Enum values `PascalCase`; macros avoided, and where unavoidable `SCREAMING_CASE` with an `ETS_` prefix; namespaces lowercase; one main class per file, file named after it in `PascalCase` with `.hpp`/`.cpp`; files kept as brief as possible. | Short, single-class files make the file name an unambiguous pointer to the code. |
| D-42 | Code-built geometry (FR-7.1) works by generating a Gmsh `.geo` script and running the `gmsh` program to produce the `.msh`. A tiny built-in mesh generator covers simple test shapes so unit tests don't need Gmsh. | Gmsh quality and exact surfaces without linking it (D-21). |
| D-43 | The documentation gate (NFR-5.1) is its own CI job, `docs`, running Doxygen with warnings as errors. | A separate job makes a documentation failure obvious. |
| D-44 | Renovate keeps pinned versions (CMake, Docker image, GitHub Actions) up to date; each update is a PR that must pass every gate. | Dependabot can't read CMake pins. |
| D-45 | No outside contributions for now; `CONTRIBUTING.md` comes when the API stabilises. | A contribution process needs a stable API to contribute to. |
| D-46 | Releases are 0.x at milestone boundaries, starting with 0.1 after milestone 3. 1.0 comes when FR-1 to FR-10 are implemented and validated; the API is then frozen under Semantic Versioning. | 0.x signals an unstable API; 1.0 marks all requirements met. |
| D-47 | Only `.geo` scripts are committed; CI generates `.msh` files with the pinned Gmsh and caches them by script content and Gmsh version. Exception: a few tiny hand-checked `.msh` fixtures for the `.msh` reader's unit tests. | Meshing coarse models takes under a second, while committed meshes (0.4–14 MB each) would bloat git history; a script and its mesh can't drift apart. |
| D-48 | D-33 (tree–cotree gauge) is the default, but is re-checked with benchmarks at milestone 5 against leaving A ungauged with a consistent right-hand side and the AMS preconditioner. | The ungauged route often converges faster; decide with numbers. |
| D-49 | Branches must be up to date with `main` before merging (required in the ruleset). The README shows status badges for CI, the rigorous tests, coverage and docs. | Checks always reflect the code as it will be on `main`; results are visible at a glance. |
| D-50 | The nightly run tests only branches whose head commit has not already passed or failed a rigorous run. If no branch has changed, the run is skipped. | Re-testing unchanged code wastes compute. |
| D-51 | The rigorous tests are a required check (`rigorous`) for merging to `main`, and can be started on demand for any branch, not only nightly (on PRs, by label: D-74). | Accuracy at full refinement is proven before merge; on-demand runs mean a PR waits only for the tests, not for the next night. |
| D-52 | The `rigorous` job has a 60-minute time limit. A study or benchmark that would push it past the limit is split up or moved to a less frequent run. | Every PR waits for this check, so the wait must not creep up as physics is added. |
| D-53 | The `.msh` reader accepts ASCII and binary 4.1 files; ASCII is implemented first. Amended by D-112: ASCII only. | Binary is several times faster to read at scale (NFR-10); ASCII keeps small fixtures readable. |
| D-54 | Volume elements are 4-node tetrahedra (Gmsh type 4) and surface elements 3-node triangles (type 2). Points (type 15) and lines (type 1) are ignored; every other type is rejected. | Matches first-order elements (D-15). Rejecting, not skipping, means a mesh saved at the wrong order can't silently lose elements. Ignoring lines and points loses no surface information (see Numerical methods). |
| D-55 | Unknown `.msh` sections are skipped; partitioned meshes and periodic links are rejected. Support for further sections is added when a feature that needs them comes into scope. | Skipping is what the format intends; partitioning and periodicity need handling v1 doesn't have, so they must fail loudly. |
| D-56 | The reader multiplies coordinates by a caller-supplied length scale (default 1.0 = metres); everything stored is SI. | `.msh` files carry no units, and CAD and Blender often work in millimetres; one explicit conversion at the boundary prevents factor-of-1000 errors (NFR-9). |
| D-57 | A tetrahedron with negative volume is an error, not reordered; so is one with zero or near-zero volume. | Fail loudly: an inside-out element means something upstream is wrong, and degenerate elements break the finite element calculation. |
| D-58 | Errors are exceptions deriving from `ets::Error` (a `std::runtime_error`): `MeshFormatError` (file path plus line number or byte offset; amended by D-112: line number only, since binary `.msh` is not read) and `MeshValidationError` (group or element concerned). | Tests can check the exact type; users get the location they need to fix their mesh. |
| D-59 | `.vtu` output: XML UnstructuredGrid; point and cell data as `Float64`; an automatic region-index cell array with the region names stored in the file; complex fields as `_re`/`_im` pairs; ASCII first, then binary (base64 inline; amended by D-113: raw appended instead). ASCII values are written with 17 significant digits (`std::numeric_limits<double>::max_digits10`); amended by D-106, which writes the shortest exact form instead. | ParaView reads it directly. `Float64` is the same IEEE double used in the solver, and 17 digits makes the ASCII round trip exact, so writing results adds no rounding error. |
| D-60 | The mesh data structure, `.msh` reader, `.vtu` writer and mesh generator live in `ets::core`. | Matches the Architecture section; a separate I/O library would add a target without a real boundary. |
| D-61 | Mesh read speed target: 2 s per million tetrahedra (binary) and 10 s per million (ASCII), on a standard GitHub-hosted Linux runner (NFR-12). Amended by D-112: the binary target is dropped. | See [Mesh read speed](#mesh-read-speed). |
| D-62 | The in-memory mesh stores nodes renumbered `0…N−1` (coordinates in metres), tetrahedra and boundary triangles as node indices plus a region index, and a region table (name, dimension, original Gmsh tag). Indices are 32-bit unsigned; a file exceeding that range is rejected. Every type is defined explicitly under [Mesh data model](#mesh-data-model). | Contiguous indices are what assembly needs; 32-bit indices halve memory against 64-bit with a limit far above NFR-10; Gmsh tags let errors point back to the file. |
| D-63 | Group rules (FR-11.7): unnamed groups, duplicate names (across volumes and surfaces), a tetrahedron in zero or several volume groups, and a triangle in several surface groups are errors; triangles in no surface group are ignored. | Every element has exactly one region, which later stages rely on; a name can never be both a material and a terminal. |
| D-64 | The mesh–scenario check (FR-13) takes plain lists of material names and terminal/boundary names and reports every mismatch in one error. | Fix a mesh in one pass, not one error at a time; milestone 8 passes in the names read from the scenario file. |
| D-65 | The box generator (FR-14) is public `ets::core` API. Tests must not rely only on axis-aligned, structured meshes: they also use meshes that are rotated, distorted or unstructured, so regular grids can't hide general errors. | Layered boxes cover early physics tests and give meshes correct by construction; axis-aligned structured grids are a special case that can mask bugs (for example, in orientation or in the handling of general element shapes). |
| D-66 | ASCII reader tests use small hand-written `.msh` files in `tests/fixtures/mesh/`, one per error case. Binary tests use a few tiny Gmsh-generated files, committed with the `.geo` script and Gmsh version that produced them. Amended by D-112: no binary reader, so no binary fixtures; one hand-written file checks that binary is rejected. | Each error case is obvious; Gmsh stays out of the CI image until milestone 3 needs it (D-47). |
| D-67 | The `.vtu` writer takes the mesh and a list of fields (name, point or cell location, 1 or 3 components (9 added by D-134), values); it checks every field's size and throws on a mismatch, and overwrites an existing file. | Catches the most common output bug, a field attached to the wrong location. |
| D-68 | "Near-zero volume" is judged by shape, not size: the quality `q = V / L_rms³` (volume over the cube of the root-mean-square edge length) is scale-independent, 0.118 for a regular tetrahedron. Elements with `q < 1e-8` are rejected. | A size cutoff wrongly rejects tiny well-shaped elements (a regular 10 µm tetrahedron has V ≈ 1.2 × 10⁻¹⁶ m³) and accepts large flat ones. Element matrices grow roughly as 1/q, so `q = 1e-8` uses about 8 of a double's 16 significant digits; below that, results become unreliable. Valid slivers (`q ≈ 1e-4`) still load. |
| D-69 | Against axis-aligned blind spots (D-65): (a) the box generator can rotate and translate the box; (b) it can move interior nodes randomly by up to 20% of a cell, with a fixed seed, keeping every element positively oriented; (c) reader and writer tests also use Gmsh-made unstructured meshes (D-66); (d) physics validation from milestone 3 uses curved Gmsh geometries. | Each covers a different blind spot: (a) axis-aligned faces, (b) identical element shapes, (c) real Gmsh output, (d) curved boundaries. The fixed seed keeps (b) reproducible. |
| D-70 | The mesh data model is defined explicitly under [Mesh data model](#mesh-data-model): plain data structs plus one immutable class, `TetrahedralMesh`, that holds the invariants. Gmsh node and element tags are used only in error messages while reading. | Explicit types before any code; one place owns validity. |
| D-71 | `TetrahedralMesh`'s constructor checks every mesh-wide invariant (indices in range, element/region kinds, unique region names, positive orientation, shape) and throws `MeshValidationError`. The reader keeps only file-specific checks (format errors, elements in several groups). | Every mesh that exists is valid, however it was built, so later stages never re-check; the generator is held to the same rules; the checks are tested once. |
| D-72 | Milestone 1 is built as seven test-first slices, one PR each, in order: (1) mesh types and `TetrahedralMesh` invariants; (2) box generator (layers and faces, then rotation and translation, then perturbation); (3) ASCII `.msh` reader; (4) mesh–scenario check; (5) ASCII `.vtu` writer; (6) binary `.msh` reader; (7) binary `.vtu` writer. Slice 6 dropped by D-112. | Each slice depends only on earlier ones; the generator gives the reader tests a mesh that is correct by construction; ASCII before binary (D-53, D-59). |
| D-73 | Binary `.vtu` output uses 64-bit array byte counts (`header_type="UInt64"`). | 32-bit counts cap each array at 4 GB; ParaView reads both. |
| D-74 | On PRs, `rigorous` runs from the PR itself while the PR has the `run-rigorous` label, re-running on each push; without the label the job fails at once (opening a PR no longer starts a run, D-135). Renovate adds the label to its own PRs. Runs started from the Actions tab or nightly test `main` and branches without a PR. Supersedes the on-demand mechanism in D-51. | Milestone 0 check: GitHub doesn't count a run started by hand toward a PR's required check, only runs triggered by the PR. The job fails rather than skips without the label, because a skipped required job counts as passing. |
| D-75 | `MeshFormatError` is added in slice 3 with the reader that throws it; slice 1 adds `Error` and `MeshValidationError`. Amends D-72. | Nothing throws `MeshFormatError` before the reader exists, and code called only from tests must not be merged (`tdd` skill). |
| D-76 | Further mesh invariants: every coordinate is finite; the mesh has at least one tetrahedron; every node is used by at least one tetrahedron; every triangle matches a face of some tetrahedron; every region contains at least one element. Each violation has its own defined error reason. | NaN coordinates would otherwise surface as misleading volume errors; unused nodes make the solver's matrix singular; a triangle off the volume mesh would silently apply a boundary condition to nothing; an empty region is almost always a mistake (D-35). |
| D-77 | `MeshValidationError` carries a reason code, the kind of item (node, tetrahedron, triangle, region or whole mesh) and its index, plus a message. The constructor reports the first violation, checking in a fixed order (see [Mesh data model](#mesh-data-model)). The `.msh` reader (slice 3) catches it and adds where in the file the item came from: the path, the Gmsh tag, and the line number (ASCII) or byte offset (binary). Amended by D-112: line numbers only. | Tests check the exact reason (`testing` skill); users get a location in their file to fix. Index checks must come first, because geometry checks on a bad index would read invalid memory. |
| D-78 | A tetrahedron (a, b, c, d) is positively oriented when (b − a) · ((c − a) × (d − a)) > 0; its volume is one sixth of that value. | Gmsh's convention: its reference tetrahedron (0,0,0), (1,0,0), (0,1,0), (0,0,1) is positive, so correct Gmsh meshes load and others fail loudly (D-57). |
| D-79 | Box generator layers: each layer has a name, thickness (m) and cell count, stacked along a chosen axis from the box's minimum corner; the box's extent along that axis is the sum of the thicknesses. A box always has at least one layer, so a single-material box is one layer and its region name is required. The other two axes each have one size and one cell count. | Layer boundaries always fall on grid planes, so no tetrahedron straddles two materials; thin and thick layers get their own resolution; resolution stays an explicit choice in each test. Only this generator has flat layers: the mesh data model and Gmsh-made meshes support any shape. |
| D-80 | The box generator names only the six outer faces (`xmin`, `xmax`, `ymin`, `ymax`, `zmin`, `zmax`), each spanning every layer; interfaces between layers get no surface group. | No planned test needs interface surfaces yet; they can be added when one does. |
| D-81 | The box transform is a rotation (axis and angle in radians, about the origin) followed by a translation: p′ = R p + t. Face names refer to the faces before the transform. | Axis–angle is the easiest form to read in a test; rotate-then-translate is the usual convention. |
| D-82 | Node perturbation moves only interior nodes; nodes on a layer interface move only within its plane. Each displacement is random with length ≤ fraction × the smallest cell edge, fraction in [0, 0.2]. Randomness comes from `std::mt19937_64` (exactly specified by the C++ standard) converted by our own code, not by standard library distributions, whose output differs between compilers. | Outer faces and material interfaces stay flat, which later analytical comparisons rely on. The smallest corner-to-face height of the cube-split tetrahedra is 0.707 × the cell edge, so two nodes each moving 0.2 of an edge can't invert an element; the mesh constructor still checks. A seed gives the same mesh on every platform. |
| D-83 | Invalid inputs to library functions throw `ets::InvalidArgumentError` (deriving from `ets::Error`), whose message names the offending field. | An input error is not a mesh error; one general type serves every later API and keeps all errors under `ets::Error` (D-58). |
| D-84 | Slice 2 is built as three PRs: 2a layers and faces; 2b rotation and translation; 2c perturbation. Amends D-72. | Each part is reviewable on its own; 2a gives later slices a working generator sooner. |
| D-85 | Each cell is split into the 6 tetrahedra of the Kuhn (Freudenthal) decomposition, which all share the cell's main diagonal; each outer face cell is split into the 2 triangles that match those tetrahedra's faces. Regions are ordered: layers (in stacking order), then `xmin`, `xmax`, `ymin`, `ymax`, `zmin`, `zmax`. | The Kuhn decomposition matches between neighbouring cells, so the mesh is conforming; matching triangles satisfy the mesh's face check (D-76). A fixed region order makes results reproducible. |
| D-86 | When the mesh constructor rejects a mesh read from a file, the reader re-throws the same `MeshValidationError` (same reason, item and index) with an optional `fileLocation()`: the path, the Gmsh tag of the node, element or physical group, and its line number. `MeshFormatError` carries the same `FileLocation`. The group rules the reader checks itself (D-63) get their own reasons: `UngroupedTetrahedron`, `ElementInSeveralGroups`, `UnnamedGroup`. | Callers keep the exact reason; users get a location in their file, e.g. `mesh.msh, line 214 (Gmsh element 1873): tetrahedron 1872: is inverted`. |
| D-87 | Physical groups on points and lines are ignored, like their elements (D-54); the naming and membership rules apply only to volume and surface groups. | CAD exports often carry such groups; failing on data we deliberately ignore would reject valid files. Wire-path coils may revisit this at milestone 5. |
| D-88 | A file that can't be opened, read or written throws `ets::FileError` (deriving from `ets::Error`) naming the path and the system's reason. | A missing file is not a format problem; the `.vtu` writer needs the same error. |
| D-89 | The ASCII reader accepts Windows line endings (CRLF) and trailing whitespace. | Common in files edited or exported on Windows; they change no values. |
| D-90 | Until slice 6, a binary `.msh` file throws `MeshFormatError` saying binary isn't supported yet. Made permanent by D-112. | Fails clearly instead of misreading bytes as text. |
| D-91 | Node and element tags may be any unique positive integers, not necessarily contiguous or ordered; duplicate tags are errors. Nodes are renumbered in ascending tag order, and nodes no tetrahedron uses (for example, ones only in ignored point or line elements) are dropped. | Gmsh leaves gaps after operations such as removing entities; the format allows them. Ascending order makes the numbering independent of block order. |
| D-92 | Mesh–scenario mismatches throw `ScenarioMismatchError` (deriving from `ets::Error`), with structured lists `missingMaterials()`, `missingBoundaries()`, `wrongKind()` and `unusedRegions()`, and a message listing them all. Replaces the `MeshValidationError` named for FR-13 earlier. | The mesh itself is valid; two inputs disagree. A separate type lets callers tell the cases apart, and the lists let tests and tools check exact names. |
| D-93 | A material name matching a surface region, or a boundary name matching a volume region, is reported as "wrong kind", not as missing. | "`copper` is a surface, not a volume" is clearer than "`copper` is missing" when the name exists. |
| D-94 | A name listed twice in the scenario (within or across the material and boundary lists) throws `InvalidArgumentError`. | Almost always a copy-paste slip; de-duplicating silently would hide it. |
| D-95 | Every region, volume or surface, must be named by the scenario; surfaces with no real condition are listed explicitly (for example as natural boundaries, once scenarios exist in milestone 8). | Follows D-35 and "nothing silently assumed": a forgotten terminal can't go unnoticed. |
| D-96 | Names match exactly and case-sensitively; the message suggests a region whose name differs only in case ("did you mean `Copper`?"). | Mixed case is the most common mismatch between CAD exports and hand-written scenarios. |
| D-97 | Missing and wrong-kind names are reported in scenario order; unused regions in mesh region order. | Stable, reproducible output that maps directly back to each input. |
| D-98 | The slice revert check also runs against an opposite stub (one that always throws, reports or changes its input) when a slice has tests whose correct outcome is that nothing happens; every new test must fail against at least one of the two stubs (`tdd` skill). | A do-nothing stub cannot fail such a test, as in slice 4's acceptance test, so it alone doesn't show the test can fail. |
| D-99 | PRs are merged with a merge commit, not squashed; each commit on a branch should be a meaningful step with a clear message. `git log --first-parent main` shows one line per PR. Amends D-31. | Keeps the full history of each change. The cost is small here: most PRs are one commit, and the extra merge commits from keeping branches up to date are acceptable. |
| D-100 | Region names must be valid UTF-8 (RFC 3629: no overlong forms, surrogates or code points above U+10FFFF) and contain no control characters (U+0000 to U+001F and U+007F to U+009F). The mesh constructor checks this after the empty-name check and before the duplicate check, invalid UTF-8 first across all regions (`InvalidUtf8RegionName`), then control characters (`ControlCharacterInRegionName`); the message quotes the name with control characters and the bytes of invalid sequences written as `\xNN`, and gives the byte offset, counting from 0. The box generator rejects such layer names with `InvalidArgumentError`, like its other name checks. The `.vtu` writer (slice 5) applies the same rule to field names. The XML-forbidden noncharacters U+FFFE and U+FFFF are not checked. | Names end up in UTF-8 XML files (`.vtu`), where a control character or invalid UTF-8 makes the whole file unreadable, even escaped; rejecting them at the mesh catches bad names from any source, with a file location for meshes read from `.msh` (D-86). |
| D-101 | A test that cannot fail against honest minimal code (an existing check that must still win, or a boundary value just outside a rejected range) is shown failing against a named mutation in its Red step, recorded in the report; only when no ordering of the behaviour list makes it fail first, and never by writing deliberately wrong code (`tdd` skill). | Found in the region-name slice (PR #22): such tests guard real mutations, so leaving them out would leave those mutations uncaught, and staging a red with wrong code proves nothing. |
| D-102 | The `.vtu` file contains the tetrahedra only; boundary triangles are not written. | A cell field then has exactly one value per tetrahedron. A surface view can come later, in a file of its own. |
| D-103 | Each cell's region is written as a `UInt32` cell array `region` that numbers the volume regions 0…V−1 in mesh order. The names go in the file's `FieldData` as a `String` array `region_names`, holding only the volume regions in the same order, each in VTK's ASCII string form: its UTF-8 bytes as numbers, then 0 (in a binary file, the bytes themselves, then 0; D-114). | The mesh's own indices would leave gaps where surface regions sit. The file is what you look at in ParaView, so it should read cleanly on its own; the translation lives in one place in the writer. |
| D-104 | A field name that is empty, invalid UTF-8 or contains a control character (the rule of D-100), is the reserved name `region`, or is already used by an earlier field (point or cell) throws `InvalidArgumentError` naming the field, for example `fields[2].name`. XML's five special characters (ampersand, less-than, greater-than, double and single quote) are escaped wherever a name is written in an attribute. | Each of these gives a file ParaView can't read, or reads ambiguously. Escaping means every other name is written safely. |
| D-105 | A field value that is NaN or infinite throws `InvalidArgumentError` naming the field and the value's index, for example `fields[1].values[7]`. | ParaView's ASCII reader doesn't handle them reliably, and a NaN in a result is almost always a bug best caught at its source. |
| D-106 | ASCII values are written with `std::to_chars` in the shortest form that reads back exactly (0.1 as `0.1`). Amends D-59, which asked for 17 significant digits. | The same exact round trip, with smaller, more readable files, and independent of the locale. |
| D-107 | `writeVtu`'s `encoding` parameter defaults to `VtuEncoding::Ascii`. Until slice 7, `VtuEncoding::Binary` throws `InvalidArgumentError`; slice 7 implements it (D-113). | The signature stays the same when binary output arrives; mirrors D-90. |
| D-108 | Array types: coordinates and fields `Float64`; `connectivity` and `offsets` `Int64`; `types` `UInt8` (10, VTK's tetrahedron). The header declares `version="1.0"`, `byte_order="LittleEndian"` and `header_type="UInt64"` (D-73). Each tuple is on its own line: one value, a 3-vector, a point, a tetrahedron's four nodes, or a region name (ASCII only; binary arrays are appended blocks, D-114). | What current VTK writes; 64-bit cell arrays fit any mesh; one tuple per line gives readable diffs. |
| D-109 | The writer checks every argument before it opens the file, so a rejected call leaves an existing file untouched. Fields are checked in list order and the first problem is reported; within a field: name, component count, value count, then values. It then writes straight to the path, overwriting any existing file, and throws `FileError` naming the path and the system's reason if the file can't be opened or written. | Fail before doing damage. Writing to a temporary file and renaming it would add complexity and hard-to-test failure paths for a rare case; it can come later if it matters. |
| D-110 | The path must end in exactly `.vtu` (lowercase). Anything else, including `.VTU` or no extension, throws `InvalidArgumentError` naming the path. | ParaView picks its reader from the extension; one spelling everywhere. |
| D-111 | Writer tests: a reviewed golden file in `tests/fixtures/vtu/`, compared byte for byte; a test-only reader in `tests/support/` that checks values read back bit for bit; and one behaviour test per rule. End-to-end tests in `tests/integration/` (CTest label `integration`, run in the `unit-tests` and `coverage` jobs) chain the pieces: `.msh` → scenario check → `.vtu` → read back, and a rotated, perturbed generated box with fields → `.vtu` → read back. | The golden file pins the exact layout a person has reviewed; the reader checks exactness without an XML library (none is approved); the chains catch mismatches between slices. |
| D-112 | The `.msh` reader stays ASCII-only: slice 6 (binary `.msh` reader) is dropped and binary files keep throwing `MeshFormatError` (D-90), whose message no longer says "yet" and tells the user to save the mesh as ASCII (Gmsh option `Mesh.Binary = 0`). Amends D-53, D-61, D-72 and NFR-12: the 2 s per million binary target is removed and the 10 s per million target applies to the ASCII reader. Revisit if users need to read binary files, or if the milestone-8 benchmark on a GitHub runner shows ASCII misses NFR-12. Binary `.vtu` (slice 7) is unaffected and will be weighed on its own measurements. | Measured with Gmsh 4.1 on a 436,971-tetrahedron box: the binary file is about 9% larger than the ASCII one (20.0 MB against 18.3 MB), and the existing ASCII reader in a Release build reads it in 0.36–0.40 s, about 0.85 s per million tetrahedra (4-core container, not a runner), already under the old binary target. Binary's only remaining gain is bit-exact coordinates; Gmsh's ASCII coordinates differ from binary by at most 1–2 ulp (5.5 × 10⁻¹⁶ relative), far below any physical effect. A second parser would add byte-order handling, byte-offset error locations, Gmsh-generated fixtures and a second set of malformed-file tests for no measurable benefit. See [Mesh read speed](#mesh-read-speed). |
| D-113 | Binary `.vtu` output writes every array as raw appended data (an `AppendedData` element with `encoding="raw"`), uncompressed, little-endian, with UInt64 byte counts (D-73). Amends D-59 and FR-12.4, which asked for base64 inline. ASCII stays the default (D-107). Compression (zlib) would need a new dependency (D-6) and is left for later if disk use calls for it. | Measured on a 436,971-tetrahedron mesh with three result fields, read by VTK 9.7.2 (ParaView's reader): ASCII 85.3 MB read in about 0.8 s; base64 inline 49.8 MB, 0.25 s; raw appended 37.4 MB, 0.01 s; zlib would give 20–27 MB. Unlike `.msh` (D-112), results hold full-precision values, which cost about 17 characters each as text against 8 bytes in binary; at 6 million tetrahedra an ASCII result is about 1.2 GB and takes about 11 s to open, for every frequency of a sweep. Raw is also simpler to write than base64. The cost: a raw file is not well-formed XML, so general XML tools can't read it; VTK and ParaView do. |
| D-114 | Binary layout: the same elements, attributes and order as ASCII (D-108), but each array is an empty element with `format="appended" offset="N"`, where N is the byte position of its block in the appended data. The `AppendedData` element (with `encoding="raw"`) follows the end of the `UnstructuredGrid` element, then a line break, three spaces and `_`, then one block per array in file order (a UInt64 byte count, then the values' bytes; a `String` array's block holds each name's bytes followed by 0), then a line break and the closing `AppendedData` and `VTKFile` tags. The writer requires a little-endian machine (a compile-time check). Tests: the test reader decodes appended blocks and checks they tile the data exactly; the positive writer and integration tests run in both encodings and check each array's `format`; a binary golden file is built by a committed Python script from this description, independently of the writer, and was checked with VTK. | Offsets and blocks are what VTK's own raw files use, so ParaView reads them directly. One layout for both encodings keeps the writer to one code path per array. Raw bytes can't be reviewed by eye, so the reviewed artefact is the short script that builds them. Big-endian machines are outside the supported platforms (D-8); a compile error is better than silently wrong files. |
| D-115 | No class diagrams in the docs for now: PlantUML is not added to the CI image. Diagrams written in PlantUML were tried on the `docs/housekeeping` branch and removed. Revisit when the API is larger, for example with diagrams rendered once and committed as images, or with a lighter renderer. | Installing `plantuml` from the archive snapshot pulls in a Java runtime and about 170 more packages (291 against 122, 376 MB against 227 MB). On 2026-12-10 snapshot.ubuntu.com was returning 503 errors and serving one package every 15–30 s, so the image build failed three times and then hit its 60-minute limit. The owner judged the diagrams not worth that cost at this stage. |
| D-116 | ParaView (BSD-3-Clause) is approved, by the owner on 2026-12-10, for the end-to-end rendering test only (extended to the field-reading test by D-155): run as a separate program (`pvpython`/`pvbatch`), never linked. Reference images for that test live with the other reviewed expected outputs, in `tests/fixtures/render/`, with a README saying how each was produced and reviewed. | Rendering is the one check that a person would see what the file means; ParaView is the viewer the project targets (FR-9, FR-12). Keeping reference images beside the golden `.vtu` files keeps every reviewed expected output in one place. |
| D-117 | The rendering test runs in its own image, `ghcr.io/zachfejes/ets-ci-render`: the main CI image plus Kitware's official headless-capable ParaView Linux binary, pinned by version and SHA-256 and rendering in software through OSMesa. It is built from `docker/render/Dockerfile` by `.github/workflows/render-image.yml`, which ends the build with a smoke render, and is used only by the `rigorous` job. Doxygen stays in the main image. | ParaView adds several hundred MB; keeping it out of the main image means the jobs that run on every push don't pull it, and a slow or failing ParaView download only affects this image (compare D-115). Ubuntu's `paraview` package is the desktop application, not a headless build. The bundle (2.8 GB unpacked) is kept intact: its desktop, Qt and GPU parts are at most about 0.5 GB, the rest is libraries headless rendering uses, and a deletion list would need maintaining on every upgrade. Doxygen is one small package whose libraries the compilers already need, so a separate docs image would cost upkeep for almost no gain; revisit if the docs gain heavy tools. |
| D-118 | End-to-end rendering test: `ets_render_box` generates a three-layer box and writes it as binary `.vtu`; `pvbatch` (OSMesa) reads it, draws it as surfaces with edges coloured by `region` from a fixed camera at 640 × 480 on white, and compares the picture with `tests/fixtures/render/box-regions.png`. A pixel differs when any colour channel differs by more than 16 of 255; the test fails when more than 0.5% of pixels differ, and then writes a difference image. CTest tests `RenderBox.WriteMesh` and `RenderBox.MatchesReference`, labelled `rigorous`, registered only when `pvbatch` is found; the rigorous job sets `ETS_REQUIRE_RENDER_TEST` so a missing `pvbatch` fails the build instead of dropping the test. Every run uploads the rendered images as a CI artifact, and a failed run also prints the rendering to the log as base64 (from a workflow step: printing it from `pvbatch` stalled the job). The two tests have timeouts of 60 s and 300 s. A reference image changes only by building the `update-render-reference` target (or taking `rendered.png` from a CI artifact), committing it with the reason, and reviewing old and new side by side in the PR; agreed by the owner on 2026-12-14. | Catches what the byte-level `.vtu` tests can't: that ParaView itself reads our files and shows the right regions. A per-pixel rule with two stated tolerances is easy to explain and to reason about, unlike `vtkImageDifference`'s aggregate error; the tolerances absorb antialiasing and small rasteriser changes, while a wrong colour, a missing layer or a moved camera changes far more than 0.5% of the picture. Uploading every rendering lets a reviewer see the picture without the rendering image. The explicit target makes updating the reference a deliberate, reviewed act. |
| D-119 | Materials live in `ets::physics` (target `ets_physics`, namespace `ets`), which depends on `ets::core`. A material has three properties: conductivity σ (S/m, absolute), relative permittivity εᵣ and relative permeability μᵣ (dimensionless). Accessors give absolute values with the CODATA 2022 constants ε₀ = 8.8541878188 × 10⁻¹² F/m and μ₀ = 1.25663706127 × 10⁻⁶ H/m. Properties are real numbers. | Published data gives εᵣ and μᵣ; μ₀ is no longer exactly 4π × 10⁻⁷ H/m. Displacement currents are not modelled (D-2), so no complex permittivity is needed. |
| D-120 | Every property is a full 3 × 3 tensor (`Tensor3`, nine components, row-major); isotropic values are `Tensor3::isotropic(v)`. The material API accepts non-symmetric tensors. A tensor counts as symmetric when every \|Tᵢⱼ − Tⱼᵢ\| ≤ 10⁻¹² × its largest \|component\|, and solvers then use its symmetric part. v1 solvers reject a non-symmetric material with an error naming the material and property. Approved by the owner on 2026-12-15. | The Hall effect (and gyrotropic ε or μ) needs non-symmetric tensors; a general type now avoids breaking the API later. A non-symmetric global matrix rules out CG and Cholesky (roughly twice the solve cost, and preconditioners such as AMS assume symmetry), so v1 keeps to symmetric materials until a milestone adds and validates the non-symmetric path. The tolerance stops rounding in a computed tensor from making it count as non-symmetric. |
| D-121 | Passivity is checked on the symmetric part ½(T + Tᵀ): for σ it must be positive semidefinite (every eigenvalue ≥ −10⁻¹² × the largest \|eigenvalue\|); for εᵣ and μᵣ positive definite (every eigenvalue > 0). Every component must be finite. Eigenvalues of the 3 × 3 symmetric part are computed by cyclic Jacobi iteration, accurate to a small multiple of machine epsilon × its Frobenius norm and exact for a diagonal tensor. Amended on 2026-12-15 with the owner's approval: the closed form first planned (Smith 1961) loses about half the digits when eigenvalues repeat, putting the zero eigenvalues of a rotated rank-one tensor near ±8 × 10⁻⁹, far outside the semidefinite tolerance. | Dissipated power E · σE (and stored energy for ε and μ) depends only on the symmetric part; the antisymmetric part pushes current perpendicular to E and does no work. A non-symmetric matrix can have complex eigenvalues, so its own eigenvalues are the wrong test. σ = 0 is allowed for insulators; the tolerance keeps a rotated semidefinite tensor from failing on rounding. |
| D-122 | Tensors are given in the global mesh frame, one per material. Orientation that varies per element (fibre directions) is future work. | Enough for uniformly anisotropic regions, with no extra API. |
| D-123 | A property's dependence on frequency f (Hz, finite, ≥ 0; 0 means static) and temperature T (K, finite, > 0) is a `PropertyModel`: constant, formula or table. A formula is a C++ callable (f, T) → `Tensor3`, which must be pure and thread-safe; its result is validated on every evaluation. Formulas in scenario files are decided at milestone 8. | A callable covers any formula at the library level without an expression parser; assembly will call it from several threads. Biological dispersion models stay future work (D-1). |
| D-124 | A property table has a frequency axis, a temperature axis, or both (a grid). Each axis has at least two strictly increasing, finite points; every entry is validated when the material is built. Values are interpolated linearly (bilinearly on a grid), component by component. Temperature is interpolated linearly in T. The frequency axis is interpolated linearly in log₁₀ f by default, or linearly in f if the table asks; a logarithmic axis must have every point > 0, so evaluating it at f = 0 throws. Evaluating outside a table's range throws: no clamping or extrapolation. Approved by the owner on 2026-12-15. | A weighted average of passive tensors is passive, so interpolated values need no further check. Material data spans decades of frequency, where interpolating linearly in f between sparse points is poor. Failing loudly beats silently using a value the data does not support; a static solve needs a material with a defined DC value. |
| D-125 | `OperatingPoint` holds the frequency, a default temperature, and optional per-region temperatures by volume-region name. `MaterialAssignment` takes a mesh and a list of materials; each volume region uses the material of the same name (D-35), checked with the FR-13 rules and errors (D-92 to D-97). Material names must be non-empty and unique. A per-region temperature naming anything but a volume region of the mesh throws `InvalidArgumentError`. `evaluate(OperatingPoint)` returns every volume region's properties, indexed by `RegionIndex`. | One object answers "what are the properties of this element's region at this operating point?", which is all a solver needs. Reusing the FR-13 rules keeps mismatch reporting consistent. |
| D-126 | Materials add no error type: invalid construction and invalid or out-of-range evaluation throw `InvalidArgumentError`, whose message names the material, the property and the offending value, plus the table's range for a table and f and T for a formula. `Material::vacuum(name)` (σ = 0, εᵣ = μᵣ = identity) is the only built-in material. Revised by D-136: a material library comes in milestone 7. | Messages say what is wrong and where (D-36). We cannot vouch for the accuracy of a built-in data library; the air box (D-34) needs vacuum. |
| D-127 | Milestone 2 is built in four slices after the design PR: 1 the `ets::physics` library and `Tensor3` with its passivity checks; 2 `PropertyModel` (constant and formula), `Material` and `Material::vacuum`; 3 property tables; 4 `OperatingPoint` and `MaterialAssignment`, with an integration test that evaluates a three-layer box with per-region temperatures and writes σ to `.vtu`. | Each slice is a small, separately reviewable PR that builds on the last. |
| D-128 | Reference material (data sets the owner has gathered, with an assessment of each) lives in `docs/reference/`: each data file has a Markdown note beside it recording what it contains, what was checked and its known issues. No build step or test reads it. The notes are Doxygen pages, and each data file is listed in `HTML_EXTRA_FILES` so the notes' links work in the published docs. Tissue data sets are examples; the library stays general (D-1). Revisit if a built-in library of materials and their properties is added; the reference material may then move into it or be removed. | Keeps the reasoning behind material choices with the data, so problems found once (such as inconsistent sources) aren't rediscovered. |
| D-129 | How slice 2 applies D-121, D-123 and D-126. `PropertyModel::formula` rejects an empty callable. `PropertyModel::evaluate(f, T)` returns the model's raw value; `knownValues()` gives the values fixed when the model was built (a constant's value, a table's entries, none for a formula). `Material`'s constructor rejects an empty name and checks every known value; `Material::evaluate` rejects a frequency that is not finite or is below 0 Hz and a temperature that is not finite or is not above 0 K, then checks each evaluated property, so a formula's result is checked on every call (constants are checked again, which is cheap). An exception thrown by a formula propagates unchanged. Messages start `material "<name>": ` and name the property, plus ` at f = … Hz, T = … K` for an evaluated value, then either `has a non-finite component` or `is not positive semidefinite\|definite: smallest eigenvalue of its symmetric part is …` (with ` S/m` for σ). The constants are in `PhysicalConstants.hpp`. | Validation lives in `Material`, which knows each property's name and passivity rule, so `PropertyModel` stays a plain value source and slice 3 tables need no checking code of their own. Wrapping a formula's own exception would hide its type and message from the caller. |
| D-130 | Conduction solves (steady current flow, and the scalar potential V of the A–V formulation) solve for the electric potential only on the volume regions whose conductivity, evaluated at the operating point, is positive definite. A region with σ = 0, such as the air box (`Material::vacuum`) or an insulator, has no potential unknowns, and the zero normal-current condition J · n = 0 on the conducting regions' boundary with it arises naturally from the weak form. No artificial conductivity is added. A region whose σ is zero along some directions but not all (positive semidefinite, but neither zero nor positive definite; for example σ = diag(1, 0, 0), an idealised conductor with no conduction at all across x) is rejected by these solvers with an error naming the material. Real materials, however anisotropic, conduct at least slightly in every direction and are unaffected: semiconductors, graphite (about 1000:1) and white matter (about 10:1) all have a positive definite σ. To model such an idealisation, give the weak directions a small conductivity instead. Each connected group of conducting regions needs a boundary condition that fixes its potential; otherwise the solver throws, naming the regions. Decided by the owner on 2026-12-16. | A σ = 0 region carries no current and leaves φ undetermined, so including it makes the global matrix singular; a small artificial σ would swap that for a badly conditioned matrix and a made-up number. Real air (about 10⁻¹⁵ to 10⁻¹³ S/m) is at least 10¹¹ times less conductive than skull, so leaving it out changes nothing measurable. Electrostatics and the magnetic formulations still mesh and solve in the air box (D-34). A σ that is zero along some direction leaves the potential undetermined along that direction inside the region, and a conducting group with nothing fixing its potential leaves it undetermined up to a constant; both would make the matrix singular, so they fail loudly with a message naming the cause instead of inside the linear solver. |
| D-131 | Static (DC) values are kept separate from frequency-dependent ones, per property. `PropertyModel::withStatic(PropertyModel staticModel)` returns a copy of the model that uses `staticModel` at f = 0 and itself at every f > 0; the static model is evaluated at (0, T), so it may depend on temperature. Without a static model, a property's main model is used at f = 0: constants and formulas work unchanged, and a logarithmic table, which has no value at 0 Hz, throws out of range with a message suggesting `withStatic`. A frequency between 0 Hz and a table's first point stays out of range: the static value is not extended upwards and the table is not extended downwards. Calling `withStatic` on a model that already has a static model throws `InvalidArgumentError`. `knownValues()` includes the static model's known values, so they are checked when the material is built (D-121, D-129). Every point of a logarithmic table axis stays > 0 Hz (D-124). Amends D-123 and D-124; built in slice 3 (D-127). Approved by the owner on 2026-12-16. | Low-frequency and DC conductivity is measured differently (electrode methods) from frequency curves (dielectric spectroscopy), the two often disagree, and tissue databases such as IT'IS list a low-frequency conductivity separately from their Cole-Cole data. Gabriel's Cole-Cole fits are unreliable below about 1 MHz, so a formula's f → 0 limit is not a trustworthy DC value either, which a table-only DC value could not fix. Per property, because usually only σ differs. Nothing is invented between 0 Hz and the first measured frequency; the possible jump between f = 0 and the lowest measured frequency reflects two different data sources, and no solve evaluates near 0 Hz without being at it. Rejected alternatives: a 0 Hz table point with a linear first segment (invents a plateau when the first measured point is high), a DC value on tables only, and interpolating in log₁₀(f + f₀) (an arbitrary offset that changes results). |
| D-132 | How slice 3 applies D-124 and D-131. Table axes: a frequency point must be finite and ≥ 0 Hz (> 0 Hz on a logarithmic axis), a temperature point finite and > 0 K, matching the operating-point rules (D-123); points strictly increasing; a one-axis table needs one value per point and a grid frequencies × temperatures values. A table over one variable ignores the other and has no range on it. The range includes its endpoints, and a table gives its entries exactly at its points. `PropertyTable` and `PropertyModel` have `outOfRangeReason(f, T)`, empty when in range; `Material::evaluate` checks it for each property before evaluating that property, so an out-of-range point is never extrapolated, and throws `material "<name>": <property> at f = … Hz, T = … K is out of range: <frequency\|temperature> must be within the table's range [a, b] <unit>`, adding a pointer to `PropertyModel::withStatic` at 0 Hz. Table construction errors start `property table: ` and name the axis and the offending point. If the model given to `withStatic` has its own static model, that one is used, since it is what the model gives at 0 Hz. The interpolation equations are in the `PropertyTable` documentation. | The table can say whether a point is in range, but only `Material` knows the material and property, so the range is asked for rather than thrown from inside the table; catching and re-throwing would also catch a formula's own exceptions, which must propagate unchanged (D-129). Points outside the operating-point domain could never be evaluated, so they are rejected when the table is built. Storing the static model's own source keeps the model non-recursive. |
| D-133 | Undefined behaviour must fail tests deterministically. The `gcc`, `clang` and `coverage` presets define `_GLIBCXX_ASSERTIONS` (`ETS_HARDENED_STDLIB`) for ets targets, so a broken standard library precondition (an out-of-range `operator[]`, `front()` on an empty container) aborts with a message naming the call. A `sanitizers` preset (Clang, `ETS_ENABLE_SANITIZERS`) builds ets targets with AddressSanitizer and UndefinedBehaviorSanitizer (`-fno-sanitize-recover=all`, leak detection on), and a `sanitizers` CI job runs the whole suite with it; any report fails the job. Floating-point division by zero is not checked, since inf and NaN are legitimate values. Release builds are unaffected. Decided by the owner on 2026-12-17. | In C++ an invalid access is undefined behaviour: it may crash, hang or silently return garbage, so a test can pass by luck. In slice 3, two mutants that removed a guard crashed only by chance, and an off-by-one in `Tensor3` made the tests hang instead of failing. The library checks cost almost nothing and don't change the ABI; the sanitizers add one CI build of a few minutes and need no new dependency (they ship with the compilers, and the CI image already has `libclang-rt-dev`). Both matter more once the solvers bring heavy indexing (milestone 3). |
| D-134 | How slice 4 applies D-125. `MaterialAssignment` checks volume regions only: it reuses `checkMeshAgainstScenario`, passing as boundaries every surface region not named by a material, so surfaces are never reported as unused (they belong to the boundary-condition check that comes with scenarios in milestone 8), while a material named after a surface is still reported as the wrong kind, and missing materials, unused volume regions and case-only differences are reported as in D-92 to D-97. A material name listed twice throws `InvalidArgumentError` ("MaterialAssignment: material \"skin\" is listed more than once") before that check. The assignment copies the mesh's regions, so the mesh need not outlive it. `evaluate` checks the operating point before evaluating anything, in this order, each failure an `InvalidArgumentError` starting "operating point: ": the frequency (finite, ≥ 0 Hz), the default temperature (finite, > 0 K), then each per-region temperature in name order (the name must be a volume region of the mesh, and the value finite and > 0 K, the message naming the region). `OperatingPoint::regionTemperatures` defaults to empty, so it can be left out of a designated initializer. `VtuField` accepts 9 components as well as 1 and 3: a 3×3 tensor, row by row (xx, xy, xz, yx, …, zz), the order ParaView reads, extending D-67. Decided by the owner on 2026-12-18. | Checking surfaces here would flag every boundary of every mesh, since materials never name them. `Material::evaluate` already rejects a bad frequency or temperature, but naming the material only; checking the operating point first says which input is wrong, and which region for a per-region temperature. Writing the full tensor keeps the off-diagonal terms that anisotropic materials and rotated meshes produce, and ParaView displays a 9-component array as a tensor natively. |
| D-135 | The `rigorous` workflow no longer runs when a PR is opened; its PR triggers are push (`synchronize`), `reopened`, `labeled` and `unlabeled`. A PR opened without the `run-rigorous` label shows the `rigorous` check as waiting, which blocks merging just as a failure would; adding the label (at creation or later) starts the run. Refines D-74. If a required check ever shows a cancelled `rigorous` run after a burst of label events, removing the label and adding it again a minute later records a fresh result. Decided by the owner on 2026-12-18. | Opening a PR and labelling it a second later started two runs; the concurrency group cancels the older, and GitHub decides a required check from the check suite it created last, which need not be the run that went on to finish. On PR #37 the cancelled run was recorded last, so the PR was blocked although the labelled run passed. Without the `opened` trigger that pair no longer happens, and nothing passes without the label: no run means no result, and a push or label removal without the label still fails at once. |
| D-136 | The project will have a library of built-in materials, built in its own milestone (7) before the simulator, which is renumbered 8, with performance renumbered 9. Entries are versioned data files, not C++ code, and an entry's properties can be given as tables, as formulas, or a mix. Formulas in data files are named models with parameters (for example a Cole-Cole dispersion or a linear temperature coefficient), since a data file can't hold C++ code (D-123). Every entry records its provenance: the source (citation and DOI, and the table, figure or equation used), measurement conditions (method, species, tissue state, temperature), the frequency and temperature range it is valid for (enforced on evaluation, as tables already are, D-124), the uncertainty or spread where the source gives one, and known caveats. Results record which entries and which library version a run used. First contents: vacuum, common conductors and dielectrics, and Gabriel's tissue models, which take over from the reference spreadsheet in `docs/reference/` as the long-term home of tissue data. Revises D-126: `Material::vacuum` stays, and the library adds materials alongside it. Validation tests keep using idealised materials defined in the tests. Decided by the owner on 2026-12-18. | D-126 declined a built-in library because the project can't vouch for published data. The library doesn't vouch for it either: it states where every value comes from and where it is valid, so a researcher can judge, cite and reproduce a run, which is more traceable than each user typing values in. Data files are easier to review, diff and cite than code, and scenario files (milestone 8) can name their entries. Nothing needs real materials before steady current flow (milestone 4) at the earliest, and they matter most once scenarios exist, so the library comes just before the simulator. |
| D-137 | Milestone 3 is built in seven slices: 0 this design; 1 the `ets::solvers` library, Eigen, and the first-order element (volume, basis gradients, element matrix with a tensor coefficient); 2 assembly, surface conditions and the linear solve, with the patch test; 3 E, D and stored energy per element, and writing φ and E to `.vtu`; 4 terminal charges and the capacitance matrix; 5 the analytical validation benchmarks and refinement studies; 6 release 0.1. Decided by the owner on 2026-12-18. Slices 1 and 2 re-cut by D-146. | Each slice is a small, separately reviewable PR, as in milestone 2 (D-127). The element and the patch test come before anything physical, because every later solver rests on them. |
| D-138 | Three rules keep later physics from forcing a refactor. (1) Conductors are always meshed volume regions with their material, and every solver assembles over every volume region it governs; no solver treats a conductor as a hole. (2) A terminal is a named surface region; what it means belongs to each solver (a fixed potential in electrostatics, an applied voltage or current in steady current flow, and later perhaps a port or a perfect-conductor surface), so surface conditions are an open set of types, not a single kind. (3) Assembly takes its coefficient tensor per element, not per region, and accepts a volume source term; it solves −∇ · (k ∇u) = f, so electrostatics (k = ε₀εᵣ, f = 0), steady current flow (k = σ) and a later heat equation (k = thermal conductivity, f = Joule loss) share it. In v1 the per-element values are copied from each element's region; the public solution types don't promise real values only. Decided by the owner on 2026-12-18. | Steady current, eddy currents, Joule heating and full-wave solves all need fields inside conductors. Per-element coefficients let a computed temperature field feed σ(T) element by element, and let fibre-oriented anisotropy (open question) be added, without changing any solver; per-region temperatures stay the input API (FR-8.3). Complex coefficients, needed from milestone 6, then stay inside assembly. |
| D-139 | Electrostatics solves −∇ · (ε₀ εᵣ ∇φ) = 0 for the potential φ (V) with first-order nodal elements over every volume region, conductors included (D-138); E = −∇φ and D = ε₀εᵣE per element. Materials are evaluated at 0 Hz (their static values, D-131) and at the operating point's temperatures: `solveElectrostatics` rejects a non-zero frequency, and a non-symmetric εᵣ (D-120), each with `InvalidArgumentError` naming what is wrong. σ is ignored. A conductor enters only through its terminal surface, held at a fixed potential; its interior comes out at that potential. Floating conductors (an isolated conductor at an unknown potential with zero net charge) are not supported in milestone 3 and are documented as such; they would be treated as dielectric. Decided by the owner on 2026-12-18. | The scalar potential is the standard, cheapest formulation for statics. Evaluating at 0 Hz makes a static solve use static data, never a high-frequency value. A floating terminal (one shared unknown potential and a zero-charge condition) fits D-138 later without a refactor. |
| D-140 | Every surface region the electrostatic solve sees gets exactly one condition, by name: `FixedPotential{voltage}` (V; a grounded surface is 0 V) or `Natural` (no condition imposed: zero normal D on the outer boundary, continuity across an interior surface). Names are checked with the FR-13 rules (D-92 to D-97), so a surface left out, misspelt or naming a volume is reported in one `ScenarioMismatchError`. Each connected group of volume regions must touch at least one fixed-potential surface; otherwise the solve throws `InvalidArgumentError` naming the regions of that group, as D-130 does for conduction. The outer boundary's choice (grounded or natural) is made per surface by the caller. Decided by the owner on 2026-12-18. | Naming every surface keeps D-95: nothing is silently assumed. A group with no fixed potential leaves φ undetermined up to a constant and makes the matrix singular, so it fails loudly before the solver runs. Grounded and natural outer boundaries bracket the open-space answer, which the air-box test uses (D-34). |
| D-141 | Capacitance is the full Maxwell capacitance matrix for the named terminals: Q = C V, C in F. Terminal j at 1 V and every other fixed-potential surface at 0 V gives column j; one solve per terminal. A terminal's charge is the sum of the assembled residual (the reaction) over its nodes, Q = Σ (K φ)ᵢ, which converges as fast as the stored energy; the energy ½ φᵀKφ = ½ VᵀCV is an independent check, tested. Grounded surfaces that aren't terminals are the reference and get no row. C is symmetric with positive diagonal; the two-terminal capacitance follows from it (documented). Decided by the owner on 2026-12-18. | The matrix covers any number of electrodes and contains the two-terminal value; N solves of a factorised matrix cost little more than one. The reaction charge avoids differentiating the field on the surface, which converges more slowly. |
| D-142 | The first linear solver is Eigen's sparse direct `SimplicialLDLT`, behind an internal interface; no Eigen type appears in the public API (D-27). Conjugate gradients with a preconditioner are added when the benchmarks need them (D-32, milestone 9). Eigen is fetched with `FetchContent` and pinned to an exact release by commit hash (chosen in slice 1, kept current by Renovate). Decided by the owner on 2026-12-18. | A direct solver has no tolerance to choose, so tests compare against exact values; the matrix is symmetric positive definite once potentials are fixed, which LDLᵀ handles. The interface keeps the choice open. |
| D-143 | Validation benchmarks (NFR-7), with Gmsh meshes made by checked-in `.geo` scripts and committed as fixtures with a README saying how each was made (as D-66): concentric spheres (C = 4πε r₁r₂ / (r₂ − r₁)); a coaxial section with natural end caps (C′ = 2πε / ln(b/a), so the 2D answer is exact); a sphere in a growing air box, whose capacitance approaches 4πε₀a, bracketed by grounded and natural outer boundaries (D-34). Coarse meshes run under `validation` on every PR; refinement studies under `rigorous` check the observed convergence rate of the capacitance and of the potential's L² error (expected 2 for first-order elements, accepted at 1.8 or more) within the 60-minute budget (D-52). Tolerances for the coarse checks are set from the first measured run and recorded in the test source and on the validation page (D-144). Decided by the owner on 2026-12-18. | Exact answers with curved geometry test the solver, the mesh reader and the geometry error together. Checking the convergence rate, not just one error, catches bugs that only show as the mesh is refined. |
| D-144 | Every solver's method must be defensible in published research. For electrostatics: (a) the design lists every modelling assumption in an [assumptions and limits table](#electrostatics-design), each with what goes wrong if it doesn't hold and how it is enforced (an error the library throws, a test, or documentation only); (b) two benchmarks are added to D-143's (the first replaced by anisotropic concentric ellipsoids, D-158): a manufactured solution, φ chosen in advance with a position-dependent anisotropic εᵣ and the matching volume source, driven through the internal assembly (D-138) because the public API has no free charge, and two-layer concentric spheres, C = 4πε₀ / [(1/r₁ − 1/rₘ)/εᵣ₁ + (1/rₘ − 1/r₂)/εᵣ₂], which tests a material interface; (c) after each linear solve K φ = b the normwise backward error η = ‖b − Kφ‖ / (‖K‖ ‖φ‖ + ‖b‖) is computed (∞-norms; Rigal and Gaches 1967, Higham, *Accuracy and Stability of Numerical Algorithms*, §7.1), and the solve throws if η exceeds 10⁻¹⁰, with a message giving η, the limit and the number of unknowns, so an ill-conditioned or broken solve can't return a quiet wrong answer. η is the smallest relative change to K and b that makes the computed φ exact, so unlike ‖b − Kφ‖ / ‖b‖ it is not thrown off by large material contrast (tissue εᵣ reaches 10⁶–10⁷ beside air) and is defined when b = 0. When the denominator is 0 (b = 0 and φ = 0, the exact answer), η is 0. A direct LDLᵀ solve normally gives η around 10⁻¹⁶ to 10⁻¹³; the limit is a first choice, so slice 2 records the measured η of its tests and the decision is revisited if they come close to it. η says only that the system was solved as given; it does not bound the discretisation error, which the refinement studies measure; (d) a Doxygen page, *Electrostatics: formulation, assumptions and validation*, is written in slice 5 and checked at release 0.1. It gives the equations and weak form, the assumptions table, each benchmark (geometry, exact solution and its literature reference, the `.geo` script), the measured errors, convergence rates and tolerances per mesh with the commit and CI run they came from, and how to reproduce them; (e) standing rule: every later solver milestone has the same table, the same kind of page and a backward-error check before its release. Decided by the owner on 2026-12-18. | "Validated" has to be something a reader can check: which assumptions hold, which are enforced, and what accuracy was measured on which code. The D-143 benchmarks are all isotropic and uniform, so without (b) the tensor path (D-120) and material interfaces would go unvalidated. A page tied to a released version can be cited, and, with the material library's provenance (D-136), every number in a result traces to its source. |
| D-145 | The rendering test's script ends with `os._exit` after flushing Python's and the C library's output, never by a normal exit, so ParaView's C++ global destructors don't run (a normal exit there sometimes hangs in Mesa; see [Rendering test: hang at exit](#rendering-test-hang-at-exit)). A change to how the script exits needs the same kind of repeated-run evidence. Decided by the owner on 2026-12-18. | The hang was traced to its cause, and skipping the destructors removes that code path: 6 of 80 runs hung before, 0 of 160 after. Nothing the test needs happens after its result is printed. |
| D-146 | Milestone 3's slices 1 and 2 are re-cut, revising D-137. Slice 1 is a fixed-potential solve end to end: the `ets::solvers` library and Eigen, the first-order element, assembly with per-element coefficients, elimination of fixed-potential nodes, the LDLᵀ solve with the backward-error check (D-144) and the patch test, behind the public `solveElectrostatics`, whose `SurfaceCondition` holds only `FixedPotential`. Slice 2 adds `Natural` surfaces. Slices 3 to 6 are unchanged. The volume source term of D-138 (3) comes with the manufactured solution of D-144 (b), its first user. (Amended by D-158: the manufactured solution is dropped, so the source term waits for its first real user, such as the heat equation's Joule loss.) Decided by the owner on 2026-12-20. | D-137's slice 1 would have added an element no production code calls, which can be tested only by making it public or by testing internals, and the owner didn't want internal code made public for tests. Cutting by behaviour keeps two small slices, each reachable through the public API. The patch test needs no `Natural` condition: a mesh whose side faces are in no surface region leaves them natural already (D-63). |
| D-147 | How slice 1 applies D-140 to fixed potentials. A node on several `FixedPotential` surfaces takes their voltage if they all agree; if two disagree, `solveElectrostatics` throws `InvalidArgumentError` naming the node, its position and the two surfaces with their voltages. A non-finite voltage throws `InvalidArgumentError` naming its surface. Condition names are checked with `checkMeshAgainstScenario`, passing as materials every volume region no condition names, so volumes are never reported as unused but a condition naming a volume is reported as the wrong kind (as D-134 does for surfaces). The input is checked in this order: frequency exactly 0 Hz (NaN rejected); the material assignment's regions; condition names; voltages; shared nodes; connected groups (D-151); the materials' evaluation; symmetric εᵣ. Decided by the owner on 2026-12-20. | Two surfaces meeting at an edge with different voltages is a modelling error with no right answer (the field is infinite there), so it fails loudly instead of letting one surface win by mesh order. Equal voltages are common: neighbouring faces of a grounded box. |
| D-148 | `MaterialAssignment::regions()` returns the copy of the mesh's regions the assignment was made from, and `solveElectrostatics` requires them to equal its mesh's regions (same count, and the same name and kind at every index), otherwise `InvalidArgumentError` names the count or the first region that differs. Decided by the owner on 2026-12-20. | `evaluate` returns properties by region index, so an assignment made for another mesh would silently give elements the wrong material. A read-only accessor is the smallest public addition that lets the solver check this. |
| D-149 | `SolverError` (deriving from `ets::Error`, in `ets::solvers`) is thrown when valid input can't be solved accurately: the LDLᵀ factorisation fails (a zero pivot), or the backward error of D-144 (c) is not at most 10⁻¹⁰ (written so that NaN also fails). Its message starts with the function's name and gives the number of unknowns, and for the backward error its value and the limit. In slice 1's tests η is between 2.9 × 10⁻¹⁷ and 1.9 × 10⁻¹⁶ for every accurate solve, at least 500 000 times below the limit, including a 10⁷ material contrast, where ‖b − Kφ‖ / ‖b‖ is 2.2 × 10⁻⁹ and would have rejected an accurate answer. Decided by the owner on 2026-12-20. | `InvalidArgumentError` would blame the caller for input that is valid; a separate type lets a caller tell "fix your input" from "this problem is beyond double precision". The measured values settle D-144's open point: the limit is far from accurate solves, and the test shows why the plain relative residual was rejected. |
| D-150 | Eigen is pinned to release 5.0.1 (commit `bc3b39870ecb690a623a3f49149a358b95c5781d`, the `5.0.1` tag on gitlab.com/libeigen/eigen), fetched with `FetchContent` in `cmake/EtsDependencies.cmake` unless `find_package(Eigen3 5.0.1)` finds an installed copy (D-28), and kept current by a Renovate custom manager. It is fetched as `SYSTEM`, so the strict warnings don't apply to its headers, and linked privately to `ets_solvers` through `$<BUILD_INTERFACE:…>`, so the installed package doesn't depend on it (D-27). clang-tidy's include-cleaner ignores `Eigen/` headers, which are umbrella headers over internal ones. Decided by the owner on 2026-12-20. | The latest release when slice 1 started. A private, build-tree-only link keeps Eigen an implementation detail: consumers need neither Eigen nor its version. |
| D-151 | A connected group (D-140) is a set of tetrahedra linked through shared nodes, found by union-find over the nodes. A group is fixed if any of its nodes lies on a `FixedPotential` surface; mesh invariants (no unused nodes, triangles on tetrahedron faces) make node connectivity the same as volume connectivity. For the first unfixed group (the one holding the first such tetrahedron in mesh order), `InvalidArgumentError` names the volume regions with a tetrahedron in that group, in mesh order. Decided by the owner on 2026-12-20. | Without the check a floating group gives a singular system, and in slice 1's test the LDLᵀ solve returned a quiet answer, not an error. Naming regions, not node numbers, tells the user which part of the model lacks a reference. |
| D-152 | How slice 2 applies D-140 to `Natural` surfaces. A `Natural` surface fixes none of its nodes: they stay unknowns, which gives D · n = 0 on the outer boundary and continuity across an interior surface, exactly as for a boundary in no surface region (D-63). A node on both a `Natural` and a `FixedPotential` surface takes the fixed voltage, since `Natural` adds no constraint to it; only `FixedPotential` voltages are checked for finiteness and for conflicts (D-147). A connected group whose surfaces are all `Natural` has no fixed potential and is rejected (D-151). Decided by the owner on 2026-12-21. | Follows from the weak form: the natural condition is what an unconstrained node already satisfies, so there is nothing to impose. Naming natural surfaces explicitly keeps D-95: a surface is never left without a stated condition by accident. |
| D-153 | Milestone 3's slice 3 is split: slice 3 adds E, D and the stored energy to `ElectrostaticSolution`; slice 3b writes φ and E to `.vtu`. `electricField` (V/m) and `displacement` (C/m²) hold one `Vector3` per tetrahedron, indexed like `TetrahedralMesh::tetrahedra()`: Eₑ = −∇φ = −Σᵢ φᵢ ∇λᵢ from the element's four corner potentials, and Dₑ = ε₀εᵣEₑ with the element's coefficient (D-138). `energy` is one total in J, W = ½ Σₑ Vₑ Eₑ · Dₑ, the exact integral of ½ E · D for piecewise-constant fields and equal to ½ φᵀKφ for the full matrix (since Kₑ = Vₑ Gₑᵀ ε Gₑ); a caller who needs each element's share has E, D and the geometry. W is the electrostatic free energy at the operating point's fixed temperatures (the reversible work done by the sources, which is what capacitance and forces need), not the materials' internal energy: with a temperature-dependent εᵣ, polarisation also exchanges heat, and the internal energy density is ½ ε₀ E² (εᵣ + T ∂εᵣ/∂T) (Landau and Lifshitz, *Electrodynamics of Continuous Media*, §10). For water near 298 K, T ∂εᵣ/∂T ≈ −107 against εᵣ ≈ 78, so the two differ greatly; this is documented on `energy`. The energy is summed in plain double precision: its terms are all non-negative, so the relative rounding error is at most about the number of terms times 10⁻¹⁶. Decided by the owner on 2026-12-22. | Writing to `.vtu` already works through `writeVtu` and `VtuField`, so it needs only a solve-to-file integration test and adds nothing the field tests depend on; two small PRs review more easily. A total matches the design's `double energy` and the check against ½ VᵀCV (D-141). |
| D-154 | How slice 3b writes an electrostatic solution to `.vtu`. A public `std::vector<VtuField> vtuFields(const ElectrostaticSolution&)` in `ets::solvers` (header `ElectrostaticVtuFields.hpp`) returns, in this order, `potential` (point, 1 component, V), `electricField` (cell, 3 components, V/m) and `displacement` (cell, 3 components, C/m²), vectors flattened x, y, z per tetrahedron and values copied unchanged; the caller passes them to `writeVtu` with the solution's mesh. D is written as well as the φ and E of D-137. The energy, a single number, is not written. `vtuFields` checks nothing itself: `writeVtu` already checks value counts against the mesh and rejects non-finite values (D-104 to D-109). Later solvers add their own `vtuFields` overload for their solution type. An integration test (D-111) solves, writes and reads back the file in ASCII and binary. Decided by the owner on 2026-12-22. | Every user would otherwise write the same flattening, and fixed names keep files from different runs comparable in ParaView. D shows continuity of the normal component across material interfaces, which E doesn't, at no extra cost. An overload per solution type keeps one name for "the fields of this result". |
| D-155 | ParaView field-reading test, which extends D-116's approval of ParaView (still a separate program, never linked) from the rendering test to this test. `ets_write_fields` solves the tilted patch test (a perturbed 3 mm slab rotated so its normal n has three non-zero components, plates at 1.5 V and −0.5 V, natural sides, εᵣ = 2I + 3nnᵀ) and writes it with `vtuFields` to an ASCII and a binary `.vtu`. For each file, `pvbatch` runs `tests/render/read_and_check_fields.py`, which opens it with ParaView's `XMLUnstructuredGridReader`, fetches the output and checks the node and tetrahedron counts, the three arrays' names, locations and component counts, and every value against the exact solution, stated independently in the script: φ = 1.5 V − (2 V) h/L at each node (h from the node's position as ParaView read it), E = (2 V/L) n and D = 5ε₀E in every tetrahedron, with the unit tests' tolerances (10⁻¹² V; 10⁻¹² of \|E\|). CTest tests `ParaViewFields.Write`, `ParaViewFields.ReadAscii` and `ParaViewFields.ReadBinary`, labelled `rigorous` and registered with the rendering test when `pvbatch` is found; the script ends with `os._exit` as D-145 requires. Decided by the owner on 2026-12-22. | The library's own round-trip tests read files with a reader written from the same understanding of the format as the writer, so a shared misreading would pass them; only ParaView, the tool users open these files in (FR-12), can show it reads them as intended. The existing rendering test writes no fields. A numeric check tests exactly that, without a reference image to maintain. |
| D-156 | Milestone 3's slice 4 is split: slice 4 adds the charge on every fixed-potential surface to `ElectrostaticSolution` (`std::map<std::string, double> surfaceCharges`, in C, by surface name, with no entry for `Natural` surfaces); slice 4b adds `capacitanceMatrix`, which rejects a non-zero voltage on a reference surface (an `InvalidArgumentError` naming it) and does one solve per terminal, reusing nothing (reusing the factorisation is left to milestone 9 or a benchmark that needs it). The charges come from the nodal reactions of D-141, rᵢ = (Kφ)ᵢ = −Σₑ Vₑ ∇λᵢ · Dₑ, computed from each tetrahedron's D. A node on several fixed surfaces (which must then have the same voltage) has one reaction, shared between those surfaces in proportion to their tributary area at the node: each fixed triangle at the node takes (Aₜ/3)/Σₜ′(Aₜ′/3). Every charging test drives non-unit voltages, so a charge read as a capacitance would show, and tests check: a parallel-plate capacitor's charges exactly; a plate split into two surfaces sharing nodes, each with σ times its own area; on a solve with a non-uniform field, that the charges sum to zero and W = ½ Σ Qₛ Vₛ; that scaling every voltage by α (from 10⁻⁹ to 10⁹ and both signs) scales φ, E, D and the charges by α and W by α²; that shifting every voltage by 10 V changes nothing but φ; and that grounding every surface gives zero charges. Decided by the owner on 2026-12-22. | Charges are useful from any solve (not only to build C), and the scaling, shift and balance checks need them public. The tributary-area share is exact for a uniform field and reduces to D-141's plain sum where no node is shared; an equal split is not exact even then, and per-group charges would need a more complex result. Two small PRs review more easily. |
| D-157 | How slice 4b builds the capacitance matrix. `capacitanceMatrix` returns a public `struct CapacitanceMatrix` (header `CapacitanceMatrix.hpp`, which also declares the function): `terminals`, the names in the caller's order, and `entries`, the N × N values in F row by row, with `at(row, column)` by index or by name; `at` throws `InvalidArgumentError` for an index out of range, an unknown name (listing the terminals) or entries that aren't N² values, since the members are public and a matrix built by hand can be inconsistent. Column j is the terminals' `surfaceCharges` (D-156) from one `solveElectrostatics` with terminal j at 1 V and the other terminals at 0 V. The entries are returned as computed, not symmetrised: the symmetry of C is tested (to 3.7 × 10⁻¹⁶ of the largest entry, measured) as a check on the solves. The input is checked before any solve, in this order, each an `InvalidArgumentError` starting "capacitanceMatrix: ": at least one terminal; no terminal listed twice; no terminal also in `otherConditions`; every `FixedPotential` in `otherConditions` exactly 0 V (NaN rejected). Everything else, such as a terminal that names no surface region or two terminals sharing a node, is reported by `solveElectrostatics` for the merged conditions. Tests check: an exact two-plate matrix in the caller's terminal order; a 0 V reference with no row; superposition on a three-terminal device with a non-uniform field, where a solve at 2.5 V, −0.7 V and 1.3 V gives Q = CV and W = ½VᵀCV; symmetry, C_ii > 0, C_ij < 0 and zero column sums; and each rejection. The superposition test's helpers moved to `tests/support` (`ElectrostaticTestMeshes`), shared with the solver tests. Decided by the owner on 2026-12-22. | A named result keeps the terminal order with the numbers, as `ElectrostaticSolution` does for a solve. Symmetrising would hide an asymmetry that signals a bad solve. Checking the terminal list first gives messages that name `capacitanceMatrix` and the terminal at fault. |
| D-158 | Milestone 3's slice 5 is built in six PRs: 5a Gmsh in the CI images and the build rules that turn the checked-in `.geo` scripts into `.msh` files; 5b concentric spheres, with the shared benchmark tools (L² error of the potential, observed convergence rate, the energy identity of D-141); 5c two-layer spheres and the coaxial section; 5d the sphere in an air box (D-34); 5e anisotropic concentric ellipsoids; 5f the *Electrostatics: formulation, assumptions and validation* page (D-144d). **The manufactured solution of D-144(b) is replaced by anisotropic concentric ellipsoids:** a uniform medium with a full, rotated εᵣ between two ellipsoids that are the spheres \|εᵣ^(−½) x\| = r₁ and r₂, whose capacitance is exactly √(det εᵣ) · 4πε₀ r₁r₂ / (r₂ − r₁) and whose potential is the spherical one at \|εᵣ^(−½) x\| (with y = εᵣ^(−½) x the equation becomes Laplace's, and the energy gains the factor det εᵣ^½). Gmsh is installed in the CI image from its official PyPI wheel (`gmsh-4.15.2-py2.py3-none-manylinux_2_24_x86_64.whl`), pinned by version and SHA-256 and updated by hand like ParaView (D-117): the module and `libgmsh` go to `/opt/gmsh`, a three-line `gmsh` command run by `python3` to `/usr/local/bin` (the wheel's own script names `python`, which Ubuntu lacks), and the X11 and GL client libraries `libgmsh` loads come from the image's archive snapshot; no display is needed. The volume source term of D-138 (3) therefore has no user in milestone 3 and is not built until one needs it (amending D-146). Because CI jobs use images by digest and an image is published only from `main`, 5a lands in three PRs: the CI image; then the rendering image rebuilt on the new CI image, with the CI workflows' digests updated; then the `rigorous` workflow's digest and the build rules. When Gmsh is missing, configuring fails with a message saying how to install it, unless the validation tests are switched off explicitly with a CMake option, so a missing Gmsh can't silently drop the benchmarks. Decided by the owner on 2026-12-22. | The manufactured solution needed a position-dependent εᵣ, a volume charge and spatially varying boundary values, none of which the library offers: it would have validated internal generality through internal headers, not what users can run. The ellipsoids test the tensor path (D-120) on curved geometry, with a convergence rate, through the public API alone, and are exact. The wheel is Gmsh's own build at the version already used for the reader's fixtures; Ubuntu 24.04 ships 4.12. |
| D-159 | The validation tests' meshes are built by CMake (amending D-47's "CI generates them"). `cmake/EtsGmsh.cmake` finds `gmsh` and requires exactly the pinned version: a configure with no Gmsh, or another version, fails with a message naming the version and the way out, `-DETS_BUILD_VALIDATION_TESTS=OFF` (default: on whenever the tests are built). `ets_add_gmsh_mesh(<target> <geo>)` meshes a checked-in `.geo` in 3D on one thread (`-nt 1`) as `.msh` 4.1 ASCII into `<build>/meshes/`, re-meshing when the script changes, and makes the test target depend on it. The tests live in `tests/validation/` (executable `ets_validation_tests`, label `validation`; refinement studies `rigorous`), and read the meshes through a generated header, `VALIDATION_MESH_DIRECTORY`. The first test, `GmshMesh`, checks the chain itself on the spherical shell the benchmarks start from: names and kinds of its regions, and every node on or between its spheres to 1e-14 relative (measured 3.3e-16). | An exact version, because a different Gmsh can make a different mesh and the benchmarks' tolerances are measured on this one; one thread, because Gmsh's parallel meshing need not give the same mesh twice. Building the meshes in CMake, rather than in a CI step, means a local build and CI make the same files the same way, and needs no cache. Checking the version at configure time fails before a long build, with an actionable message (the user's choice of failing loudly). |
| D-161 | Application code is built one behaviour at a time: each behaviour's Red → Green → Refactor cycle is finished and committed before the next behaviour's test is written, one commit per cycle (test, production code and refactor together; the Red result quoted in the message). Recorded in the `/tdd` skill, so it applies to every project using the skill, and referenced from CLAUDE.md. Refines D-99. | Slices up to milestone 3 were committed as one or two commits each, and slice 5b's test helpers were written as a batch of tests against stubs, then implemented together. Per-cycle commits make the process reviewable in the PR, keep every commit buildable and green for `git bisect`, and make each test's red evidence come from the code the earlier cycles left rather than from a slice-wide stub. |

## Physics & modelling

### Governing equations

- Electrostatics (FR-3) and magnetostatics (FR-4).
- Low-frequency (quasi-static) time-harmonic fields for FR-5 (D-2): eddy currents, inductive coupling and skin effect. Displacement currents and wave propagation are not modelled in v1.
- Magnetostatics and eddy currents use the A–V formulation with a tree–cotree gauge (D-33).
- **Why a gauge is needed.** Only B = ∇×A is physical, and ∇×(∇φ) = 0 for any scalar φ, so A + ∇φ gives the same field as A. With edge elements this makes the system matrix singular: every discrete gradient is a solution of the homogeneous problem.
- **Tree–cotree gauge.** Treat the mesh's nodes and edges as a graph. A spanning tree connects every node with no loops; the remaining edges form the cotree, and each cotree edge closes exactly one loop with tree edges. Setting A = 0 on tree edges removes exactly the gradient freedom, because a nodal function is fully determined by its differences along tree edges. The cotree edges keep the physical content: the circulation of A around each loop, which equals the magnetic flux through it. The result is a unique A and a non-singular system, at the cost of building one spanning tree. The exact variant used with V in conductors is derived in the physics docs at milestone 5.
- The domain is truncated by an air box with simple boundary conditions on its outer surface (D-34).

### Tissue models & material properties

- v1 materials are general: each has electrical and magnetic properties that may depend on frequency and temperature (FR-8). Materials are linear and may be isotropic or anisotropic; dependence is given by a formula or an interpolated table (D-17). Temperature is an input (D-16). The design is in [Material data model](#material-data-model).
- Reference data and assessments are in `docs/reference/` (D-128); the first is a [scalp-to-brain layer set](docs/reference/scalp-to-brain-layers-em-properties.md).
- Biological tissue (layered tissue, published tissue property data, dispersion models) is the eventual target and builds on this material model.

### Material data model

Defined before implementation, like the mesh data model (D-119 to D-126). One public type per header (D-41), in `ets::physics`, namespace `ets`. SI units throughout (NFR-9): frequency in Hz, temperature in K, conductivity in S/m; εᵣ and μᵣ are dimensionless.

```cpp
// PhysicalConstants.hpp
inline constexpr double VACUUM_PERMITTIVITY = 8.8541878188e-12;  // ε₀, F/m (CODATA 2022)
inline constexpr double VACUUM_PERMEABILITY = 1.25663706127e-6;  // μ₀, H/m (CODATA 2022)

struct Tensor3 {                          // components[3 * i + j] = T_ij (row-major)
  std::array<double, 9> components;
  static Tensor3 isotropic(double value); // value × identity
  bool isSymmetric() const;               // within the D-120 tolerance
  Tensor3 symmetricPart() const;          // ½(T + Tᵀ)
  std::array<double, 3> symmetricPartEigenvalues() const;  // ascending (D-121)
  bool isPositiveDefinite() const;        // εᵣ, μᵣ (D-121)
  bool isPositiveSemidefinite() const;    // σ, within the D-121 tolerance
};

enum class FrequencyScale { Linear, Logarithmic };  // FrequencyScale.hpp

class PropertyTable {                     // D-124
 public:
  static PropertyTable overFrequency(std::vector<double> frequencies, std::vector<Tensor3> values,
                                     FrequencyScale scale = FrequencyScale::Logarithmic);
  static PropertyTable overTemperature(std::vector<double> temperatures, std::vector<Tensor3> values);
  // values[i * temperatures.size() + j] is the value at (frequencies[i], temperatures[j])
  static PropertyTable overFrequencyAndTemperature(std::vector<double> frequencies,
                                                   std::vector<double> temperatures,
                                                   std::vector<Tensor3> values,
                                                   FrequencyScale scale = FrequencyScale::Logarithmic);
  Tensor3 evaluate(double frequency, double temperature) const;  // interpolated, within range
  const std::vector<Tensor3>& entries() const;
  std::optional<std::string> outOfRangeReason(double frequency, double temperature) const;  // D-132
};

class PropertyModel {                     // D-123
 public:
  using Formula = std::function<Tensor3(double frequency, double temperature)>;
  static PropertyModel constant(Tensor3 value);
  static PropertyModel formula(Formula formula);
  static PropertyModel table(PropertyTable table);
  PropertyModel withStatic(PropertyModel staticModel) const;  // used at f = 0 (D-131)
  std::optional<std::string> outOfRangeReason(double frequency, double temperature) const;  // D-132
  Tensor3 evaluate(double frequency, double temperature) const;  // raw value, unchecked (D-129)
  std::vector<Tensor3> knownValues() const;  // values fixed at construction (D-129)
};

struct MaterialProperties {               // one material at one (f, T)
  Tensor3 conductivity;                   // σ, S/m
  Tensor3 relativePermittivity;           // εᵣ
  Tensor3 relativePermeability;           // μᵣ
  Tensor3 permittivity() const;           // ε₀ εᵣ, F/m
  Tensor3 permeability() const;           // μ₀ μᵣ, H/m
};

class Material {
 public:
  Material(std::string name, PropertyModel conductivity, PropertyModel relativePermittivity,
           PropertyModel relativePermeability);   // validates constants and table entries (D-121)
  static Material vacuum(std::string name);
  const std::string& name() const;
  MaterialProperties evaluate(double frequency, double temperature) const;
};

struct OperatingPoint {                   // D-125
  double frequency;                                  // Hz, ≥ 0 (0 for statics)
  double temperature;                                // K, for every region not listed below
  std::map<std::string, double> regionTemperatures{};  // K, by volume-region name (D-134)
};

class MaterialAssignment {
 public:
  MaterialAssignment(const TetrahedralMesh& mesh, std::vector<Material> materials);
  // indexed by RegionIndex; empty for surface regions
  std::vector<std::optional<MaterialProperties>> evaluate(const OperatingPoint& point) const;
};
```

**What a tensor's entries mean.** A property tensor maps a field to the material's response, for example Ohm's law @f$ \mathbf{J} = \sigma \mathbf{E} @f$, so @f$ \sigma_{ij} @f$ is the current density along axis i produced by a 1 V/m field along axis j. Diagonal entries are the response along each axis; off-diagonal entries couple axes and appear when the material's natural (principal) axes are not aligned with the mesh axes. For permittivity @f$ \mathbf{D} = \varepsilon_0 \varepsilon_r \mathbf{E} @f$ and for permeability @f$ \mathbf{B} = \mu_0 \mu_r \mathbf{H} @f$ the entries mean the same. Passive, unbiased materials give symmetric tensors; the Hall effect (conduction in a static magnetic field) adds an antisymmetric part that does no work (D-120, D-121).

### Electrostatics design

Defined before implementation, like the material data model (D-137 to D-144). Public types in `ets::solvers`, namespace `ets`, one per header (D-41). SI units (NFR-9): potential in V, field in V/m, charge in C, energy in J, capacitance in F.

**Equations.** In every volume region, with no free charge (sources are terminal voltages, D-18):

−∇ · (ε₀ εᵣ ∇φ) = 0,  E = −∇φ,  D = ε₀ εᵣ E.

The weak form, for every test function v that is zero on fixed-potential surfaces, is ∫ ∇v · (ε₀εᵣ ∇φ) dV = 0; the natural condition D · n = 0 comes out of it with nothing imposed. With first-order (linear) basis functions on a tetrahedron, ∇φ is constant per element, and the element matrix is Kₑ = Vₑ Gₑᵀ (ε₀εᵣ) Gₑ, where Vₑ is the volume and the columns of the 3 × 4 matrix Gₑ are the gradients of the four basis functions. The stored energy is W = ½ ∫ E · D dV = ½ φᵀKφ.

**Conductors and terminals (D-138, D-139).** A conductor is a meshed volume region like any other; its terminal surface is held at a fixed potential, and its interior comes out at that potential because E = 0 there. σ plays no part in electrostatics.

```cpp
// Surface conditions (D-140)
struct FixedPotential { double voltage; };          // V; 0 V for a grounded surface
struct Natural {};                                   // nothing imposed: D · n = 0 on the outer boundary
using SurfaceCondition = std::variant<FixedPotential, Natural>;   // grows with later solvers (D-138)

struct ElectrostaticSolution {
  std::vector<double> potential;        // V, per node
  std::vector<Vector3> electricField;   // V/m, per tetrahedron
  std::vector<Vector3> displacement;    // C/m², per tetrahedron
  double energy;                        // J
};

// Throws ScenarioMismatchError if `conditions` doesn't name exactly the mesh's surface regions,
// InvalidArgumentError for a non-zero frequency, a non-symmetric εᵣ, or a group of volume
// regions with no fixed potential (naming them).
ElectrostaticSolution solveElectrostatics(const TetrahedralMesh& mesh,
                                          const MaterialAssignment& materials,
                                          const OperatingPoint& point,
                                          const std::map<std::string, SurfaceCondition>& conditions);

// Maxwell capacitance matrix, in F, rows and columns in `terminals` order (D-141).
// Each terminal is driven at 1 V in turn, with every other terminal and every FixedPotential
// surface in `otherConditions` at 0 V (the reference); Natural surfaces stay natural.
// Returns a CapacitanceMatrix: the terminal names and the entries (D-157).
CapacitanceMatrix capacitanceMatrix(const TetrahedralMesh& mesh,
                                    const MaterialAssignment& materials,
                                    const OperatingPoint& point,
                                    std::span<const std::string> terminals,
                                    const std::map<std::string, SurfaceCondition>& otherConditions);
```

Exact signatures are settled in the slices that add them and recorded in the API table. Assembly, the per-element coefficients (D-138) and the linear solver (D-142) are internal.

**Assumptions and limits (D-144).** Every result from the electrostatic solver rests on these. *Enforced* means the library throws rather than return a result; *tested* means a test checks the claim; *documented* means only the documentation protects the user.

| Assumption | What goes wrong if it doesn't hold | How it is enforced |
|---|---|---|
| Fields are static (∂/∂t = 0). | Displacement and conduction currents are missing; where they matter the answer is wrong. | Enforced: a non-zero frequency is rejected (D-139). |
| Materials are linear: εᵣ depends on frequency and temperature, not on the field. | Field-dependent materials (ferroelectrics, saturation) can't be represented. | By construction: `PropertyModel` takes only f and T (D-123). Documented. |
| εᵣ is symmetric and positive definite. | A non-symmetric tensor needs a different solver; a non-positive one is not passive and makes the problem ill-posed. | Enforced: non-symmetric εᵣ rejected (D-120, D-139); positive definiteness checked by `Material` (D-121). |
| Material values are used only within their stated range. | Extrapolated data can be far off. | Enforced: tables reject f and T outside their range (D-123); library entries carry their validity range (D-136). |
| Each region has one uniform temperature. | Thermal gradients inside a region are ignored. | Documented; per-region temperatures via `OperatingPoint` (D-134). |
| The stored energy is the electrostatic free energy at fixed temperature, W = ½ ∫ E · D dV. | Read as the materials' internal energy or used for heat bookkeeping, it omits the heat exchanged on polarisation, ½ ε₀ T (∂εᵣ/∂T) E² per unit volume, which for water is larger than ½ ε₀ εᵣ E² itself. | Documented on `ElectrostaticSolution::energy` (D-153). |
| No free volume charge. | Space charge (e.g. a semiconductor depletion region) is missing. | By construction: the public API has no charge input. Documented. |
| A conductor is ideal and its terminal surface encloses it, so its interior is equipotential (E = 0). | A partly covered conductor, or one whose own resistance matters, is modelled wrongly. | Tested in the benchmarks (interior potential equals the terminal voltage). The enclosure is the user's modelling choice: documented. |
| No floating conductors (every conductor is a terminal). | An isolated conductor is treated as a dielectric, which gives a wrong field near it. | Documented as unsupported (D-139). |
| Open space is truncated by an air box with grounded or natural outer surfaces. | Too small a box biases capacitance up (grounded) or down (natural). | Tested: the air-box benchmark shows the two bracketing the answer and converging as the box grows (D-34, D-143). Documented, with guidance on box size. |
| Curved surfaces are approximated by flat triangles. | A geometric error of order h², added to the discretisation error. | Tested: the curved benchmarks include it in the measured convergence rate (D-143). |
| First-order elements: φ, energy and capacitance converge as h², E and D as h, and E is constant per element. | Too coarse a mesh, or a field read from one element near a sharp edge, gives a misleading value. | Tested: refinement studies check the rates (D-143). Documented: users should run their own refinement study, and the page says how. |
| The linear system is solved accurately. | A singular or ill-conditioned matrix could give a quiet wrong answer. | Enforced: a group of volume regions with no fixed potential is rejected (D-140, D-151), a failed factorisation throws `SolverError` (D-149), and the backward error of every solve must be at most 10⁻¹⁰ (D-144). |

**Verification and validation (D-143, D-144).** The patch test (slice 1, D-146) shows that the element and assembly reproduce a linear potential exactly on any mesh. Concentric spheres, two-layer spheres, the coax and the sphere in an air box check physical answers on curved Gmsh geometry; anisotropic concentric ellipsoids check the full, rotated tensor path on curved geometry (D-158). Each has a refinement study with convergence rates. The energy identity of D-141 is checked in every case. The results and how to reproduce them are published on the *Electrostatics: formulation, assumptions and validation* documentation page.

**Not in milestone 3.** Floating conductors (D-139); free charge density; non-symmetric εᵣ (D-120); multithreading (OpenMP, milestone 9).

### Numerical methods

- **Finite element method** on tetrahedral meshes (D-14), first-order elements in v1 (D-15).
- **Linear solvers:** Eigen's built-in direct and iterative solvers to start; a dedicated preconditioner only if benchmarks show the need (D-32).
- **Candidate preconditioner: hypre (not approved).** [hypre](https://github.com/hypre-space/hypre) is Lawrence Livermore National Laboratory's library of scalable preconditioners, dual-licensed MIT / Apache-2.0. Two parts are relevant:
  - **BoomerAMG**, algebraic multigrid for scalar problems (electrostatics, steady current flow). Plain CG needs more iterations as the mesh is refined; multigrid keeps the iteration count nearly constant, so solve time grows roughly in proportion to problem size.
  - **AMS** (Auxiliary-space Maxwell Solver), for curl–curl problems on first-order edge elements (magnetostatics, eddy currents). Generic multigrid fails here because of the huge gradient null space (the freedom the gauge removes). AMS splits the error into a gradient part and a remaining part, maps each onto auxiliary nodal problems that BoomerAMG solves well, and needs only the discrete gradient matrix (edges to nodes) and the node coordinates. It handles non-conducting regions and ungauged systems.
  - Costs: a compiled C library (can be built without MPI), and matrices must be converted to hypre's format. Proposed for approval only if milestone 5–8 benchmarks justify it (D-32, D-48).
- **Why a volume mesh is always needed.** Scripted geometry and STEP files describe surfaces exactly, but the unknown fields exist throughout the volumes (inside conductors and in the surrounding media). FEM breaks each volume into tetrahedra and integrates over each one with numerical quadrature. The exact surfaces define where material regions meet, and the mesher places element faces on them. First-order tetrahedra approximate curved surfaces with flat facets; this geometric error shrinks as the mesh is refined, and higher-order (curved) elements remove most of it later.

### Mesh representation

- **Curved surfaces are represented by triangles, not by lines or points.** Gmsh writes point elements at geometry corners and line elements along geometry edges, alongside the triangles and tetrahedra. A curved surface, such as a wire's cylindrical face, is meshed as many triangles whose corners lie on the true surface; the tetrahedra fill the volume behind it. Ignoring points and lines (D-54) therefore loses no surface or volume: it drops only the outlines of the geometry, which v1 doesn't use. With first-order elements, each triangle is flat, so curved surfaces are faceted however the mesh is read; refinement shrinks that error, and curved higher-order elements remove most of it later (D-15).
- **One exception to revisit:** a coil described as a wire path (FR-5.3) could come from a mesh as line elements in a named 1-D physical group. Whether wire paths come from the mesh or from the scenario is decided with milestone 5; the reader may then need to keep named line groups.

### Mesh data model

Defined explicitly before implementation (D-62, D-70). One public type per header (D-41), all in `ets::core`, namespace `ets`. Coordinates are in metres (NFR-9).

```cpp
using NodeIndex   = std::uint32_t;   // 0 … N−1, contiguous
using RegionIndex = std::uint32_t;   // index into TetrahedralMesh::regions()

struct Vector3 { double x; double y; double z; };

enum class RegionKind { Volume, Surface };

struct Region {
  std::string name;              // unique across volumes and surfaces
  RegionKind kind;
  std::optional<int> gmshTag;    // physical group tag from the .msh file; empty for generated meshes
};

struct Tetrahedron { std::array<NodeIndex, 4> nodes; RegionIndex region; };  // positively oriented
struct Triangle    { std::array<NodeIndex, 3> nodes; RegionIndex region; };  // a boundary or interface facet

class TetrahedralMesh {          // immutable; every instance satisfies the invariants below
public:
  TetrahedralMesh(std::vector<Vector3> nodes, std::vector<Tetrahedron> tetrahedra,
                  std::vector<Triangle> boundaryTriangles, std::vector<Region> regions);
  std::span<const Vector3>     nodes() const noexcept;
  std::span<const Tetrahedron> tetrahedra() const noexcept;
  std::span<const Triangle>    boundaryTriangles() const noexcept;
  std::span<const Region>      regions() const noexcept;
  std::optional<RegionIndex>   findRegion(std::string_view name) const;
};
```

**Invariants checked by the constructor (D-71, D-76, D-77)**, in this order. The first failure throws a `MeshValidationError` with the reason shown:

| # | Invariant | Reason | Item |
|---|---|---|---|
| 1 | The mesh has at least one tetrahedron | `NoTetrahedra` | mesh |
| 2 | Every node index is less than the node count | `NodeIndexOutOfRange` | tetrahedron or triangle |
| 3 | Every region index is less than the region count | `RegionIndexOutOfRange` | tetrahedron or triangle |
| 4 | Every tetrahedron's region is a `Volume` region, every triangle's a `Surface` region | `RegionKindMismatch` | tetrahedron or triangle |
| 5 | Region names are non-empty | `EmptyRegionName` | region |
| 6 | Region names are valid UTF-8 (D-100) | `InvalidUtf8RegionName` | region |
| 7 | Region names contain no control characters (U+0000 to U+001F, U+007F to U+009F; D-100) | `ControlCharacterInRegionName` | region |
| 8 | Region names are unique | `DuplicateRegionName` | region (the second occurrence) |
| 9 | Every region contains at least one element | `EmptyRegion` | region |
| 10 | Every coordinate is finite | `NonFiniteCoordinate` | node |
| 11 | Every node is used by at least one tetrahedron | `UnusedNode` | node |
| 12 | Every triangle matches a face of some tetrahedron | `TriangleNotOnTetrahedronFace` | triangle |
| 13 | No tetrahedron is inverted: (b − a) · ((c − a) × (d − a)) is not negative (D-78) | `InvertedTetrahedron` | tetrahedron |
| 14 | Every tetrahedron has shape quality `q = V / L_rms³ ≥ 1e-8` (D-68) | `DegenerateTetrahedron` | tetrahedron |

Every message starts with the item and its index, for example `tetrahedron 3: is inverted …`, or `mesh: …` for the whole mesh. A zero-volume tetrahedron fails check 14 (its quality is 0), not check 13. Together, checks 13 and 14 require positive volume.

**Other public API in `ets::core`:**

| Item | Purpose |
|---|---|
| `std::string_view libraryVersion() noexcept` | The library's version, e.g. `0.0.0` (from CMake's project version). |
| `class Error : public std::runtime_error` | Base of every ets exception (D-58). `FileError` and `InvalidArgumentError` inherit its constructor (message only). |
| `class MeshFormatError : public Error` | Malformed `.msh` file. `fileLocation()` returns the `FileLocation`; the message starts with the file name and line, e.g. `mesh.msh, line 12: …` (D-58, D-86). Constructor: `MeshFormatError(FileLocation location, const std::string& problem)`. |
| `struct FileLocation { std::filesystem::path path; std::optional<std::uint64_t> line; std::optional<std::uint64_t> gmshTag; }` | Where in an input file something was found (D-86). |
| `class FileError : public Error` | A file that can't be opened, read or written; the message names the path and the system's reason (D-88). |
| `class MeshValidationError : public Error` | A mesh that breaks a rule. Holds `reason()` (nested `enum class Reason`, one value per invariant above), `item()` (nested `enum class Item { Mesh, Node, Tetrahedron, Triangle, Region }`) and `index()`; the message names the item and what is wrong. For a mesh read from a file, `fileLocation()` gives the path, line and Gmsh tag, and the message starts with them (D-77, D-86). Three reasons are raised only by the reader: `UngroupedTetrahedron`, `ElementInSeveralGroups`, `UnnamedGroup` (D-86). Constructors: `(Reason, Item, std::size_t index, const std::string& message)`, plus an overload taking a trailing `FileLocation`. |
| `TetrahedralMesh readMsh(const std::filesystem::path& path, double lengthScale = 1.0)` | FR-11. |
| `enum class VtuEncoding { Ascii, Binary }` | FR-12.4: ASCII text, or raw appended binary (D-113). |
| `enum class FieldLocation { Point, Cell }` | Where a field's values live. |
| `struct VtuField { std::string name; FieldLocation location; int components; std::vector<double> values; }` | One output array: 1, 3 or 9 components (a 9-component array is a 3×3 tensor, row by row; D-134), values tuple by tuple (x, y, z of the first item, then the next); complex fields are passed as two fields named `<name>_re` and `<name>_im`. Names and values are checked by `writeVtu` (D-104, D-105). |
| `void writeVtu(const std::filesystem::path& path, const TetrahedralMesh& mesh, std::span<const VtuField> fields, VtuEncoding encoding = VtuEncoding::Ascii)` | FR-12; tetrahedra only, with a `region` cell array and `region_names` (D-102 to D-110). |
| `void checkMeshAgainstScenario(const TetrahedralMesh& mesh, std::span<const std::string> materialNames, std::span<const std::string> boundaryNames)` | FR-13; throws one `ScenarioMismatchError` listing every mismatch (D-92 to D-97), or `InvalidArgumentError` for a name listed twice. |
| `class ScenarioMismatchError : public Error` | `missingMaterials()`, `missingBoundaries()`, `wrongKind()`, `unusedRegions()`: each a `const std::vector<std::string>&` (D-92). Constructor: `ScenarioMismatchError(Mismatches mismatches, const std::string& message)`, where the nested `struct Mismatches` holds the four lists. |
| `class InvalidArgumentError : public Error` | An invalid argument to a library function; the message names the field (D-83). |
| `enum class Axis { X, Y, Z }` | A coordinate axis. |
| `struct BoxLayer { std::string name; double thickness; std::uint32_t cells; }` | One layer of a generated box (D-79). |
| `struct BoxMeshSpec` / `TetrahedralMesh generateBoxMesh(const BoxMeshSpec& spec)` | FR-14. Slice 2a members: `Vector3 minCorner` (m); `Axis layerAxis`; `std::vector<BoxLayer> layers` (at least one, stacked from `minCorner`); `std::array<double, 2> crossSectionSize` and `std::array<std::uint32_t, 2> crossSectionCells` for the other two axes, in x, y, z order (for `layerAxis = Z`: x then y). Slice 2b adds `std::optional<BoxTransform> transform`, with `BoxTransform { Vector3 rotationAxis; double rotationAngle; Vector3 translation; }`: the axis need not be unit length but must be non-zero and finite; the angle is in radians, positive by the right-hand rule about the axis; p′ = R p + t (D-81). Slice 2c adds `std::optional<BoxPerturbation> perturbation`, with `BoxPerturbation { double fraction; std::uint64_t seed; }`: fraction in [0, 0.2]. Perturbation happens before the transform, in the box's own frame; each interior node moves by a vector drawn uniformly from a ball of radius fraction × the smallest cell edge (rejection sampling from the cube, 53-bit doubles from `std::mt19937_64`), and a node on a layer interface has its component along the layer axis removed (D-82). Nodes are processed in index order, so a seed always gives the same mesh. |

**Public API in `ets::physics`** (link `ets::physics`, which brings in `ets::core`):

| Item | Purpose |
|---|---|
| `struct Tensor3 { std::array<double, 9> components; }` | A general 3 × 3 material-property tensor, row-major (D-120). `isotropic(v)`; `isSymmetric()` within 10⁻¹² of the largest \|component\|; `symmetricPart()`; `symmetricPartEigenvalues()`, ascending, by Jacobi iteration; `isPositiveDefinite()` and `isPositiveSemidefinite()` on the symmetric part (D-121). Every check returns false if a component is not finite. |
| `VACUUM_PERMITTIVITY`, `VACUUM_PERMEABILITY` | ε₀ (F/m) and μ₀ (H/m), CODATA 2022 (D-119), in `PhysicalConstants.hpp`. |
| `class PropertyTable`, `enum class FrequencyScale` | A property tabulated over frequency, temperature or both (D-124): `overFrequency`, `overTemperature`, `overFrequencyAndTemperature` (frequency-major values), with `FrequencyScale::Logarithmic` (default) or `Linear`. Interpolates linearly, component by component (bilinearly on a grid), in log₁₀ f or f and in T; `evaluate`, `entries()` and `outOfRangeReason`. Axis rules and messages in D-132. |
| `class PropertyModel` | How a property depends on frequency (Hz) and temperature (K) (D-123): `constant(Tensor3)`, `formula(Formula)` (a non-empty `std::function<Tensor3(double frequency, double temperature)>`) or `table(PropertyTable)`. `withStatic(model)` adds a separate model used at f = 0 (D-131). `evaluate(f, T)` gives the raw value, `knownValues()` the values fixed at construction (D-129), and `outOfRangeReason(f, T)` why a point is outside a table, if it is (D-132). |
| `struct MaterialProperties` | One material's `conductivity` (S/m), `relativePermittivity` and `relativePermeability` at one (f, T); `permittivity()` (F/m) and `permeability()` (H/m) scale by ε₀ and μ₀. |
| `class Material` | A named material: `Material(name, conductivity, relativePermittivity, relativePermeability)` checks the name and every known value against D-121; `evaluate(f, T)` checks f and T, then for each property checks a table's range, evaluates it and checks the result; `vacuum(name)` gives σ = 0, εᵣ = μᵣ = identity (D-126). Every failure throws `InvalidArgumentError` naming the material, property and value (D-129). |
| `struct OperatingPoint` | `frequency` (Hz, ≥ 0, 0 for statics), `temperature` (K, > 0, for every region not listed) and `regionTemperatures` (K, by volume-region name; defaults to empty) (D-125, D-134). |
| `class MaterialAssignment` | `MaterialAssignment(const TetrahedralMesh& mesh, std::vector<Material> materials)` fills each volume region with the material of the same name; throws `InvalidArgumentError` for a name listed twice and `ScenarioMismatchError` for missing materials, materials named after surfaces and volume regions without a material; surfaces are not checked. Keeps a copy of the regions, not a reference to the mesh. `evaluate(const OperatingPoint&)` checks the operating point, then returns `std::vector<std::optional<MaterialProperties>>` indexed by `RegionIndex`: each volume region's properties at its temperature, and no value for a surface (D-125, D-134). `regions()` returns the copied regions as a `std::span<const Region>` (D-148). |

**Public API in `ets::solvers`** (link `ets::solvers`, which brings in `ets::physics` and `ets::core`; D-139 to D-151):

| Item | Purpose |
|---|---|
| `struct FixedPotential { double voltage; }` | Holds every node of a surface at `voltage` (V, finite) (D-140). |
| `struct Natural {}` | Imposes nothing on a surface: D · n = 0 on the outer boundary, continuity across an interior surface (D-140, D-152). |
| `using SurfaceCondition = std::variant<FixedPotential, Natural>` | The condition of one surface region (D-140). |
| `struct ElectrostaticSolution { std::vector<double> potential; std::vector<Vector3> electricField; std::vector<Vector3> displacement; double energy; std::map<std::string, double> surfaceCharges; }` | φ at every node, in V, by `NodeIndex`; E (V/m) and D (C/m²) in every tetrahedron, indexed like `tetrahedra()`; the stored energy W = ½ ∫ E · D dV, in J; the charge on each fixed-potential surface, in C, by name (D-139, D-153, D-156). |
| `ElectrostaticSolution solveElectrostatics(const TetrahedralMesh& mesh, const MaterialAssignment& materials, const OperatingPoint& point, const std::map<std::string, SurfaceCondition>& conditions)` | FR-3: solves −∇ · (ε₀εᵣ∇φ) = 0 with first-order tetrahedra and fixed potentials (D-139). Checks its input in the order of D-147, throwing `InvalidArgumentError` or `ScenarioMismatchError`, and throws `SolverError` for a failed factorisation or a backward error above 10⁻¹⁰ (D-149). |
| `std::vector<VtuField> vtuFields(const ElectrostaticSolution& solution)` | The solution's `potential` (point, V), `electricField` (cell, V/m) and `displacement` (cell, C/m²), in that order, for `writeVtu` with the solution's mesh (D-154). |
| `struct CapacitanceMatrix { std::vector<std::string> terminals; std::vector<double> entries; double at(std::size_t row, std::size_t column) const; double at(std::string_view row, std::string_view column) const; }` | The Maxwell capacitance matrix in F: the terminal names in row and column order and the N × N entries row by row; `at` checks the indices or names and the entry count, throwing `InvalidArgumentError` (D-157). |
| `CapacitanceMatrix capacitanceMatrix(const TetrahedralMesh& mesh, const MaterialAssignment& materials, const OperatingPoint& point, std::span<const std::string> terminals, const std::map<std::string, SurfaceCondition>& otherConditions)` | One `solveElectrostatics` per terminal, with that terminal at 1 V and the others at 0 V; every `FixedPotential` in `otherConditions` is the 0 V reference (D-141, D-156, D-157). |
| `class SolverError : public Error` | Valid input that can't be solved accurately; the message gives the number of unknowns and, for the backward error, its value and the limit (D-149). |


### Mesh read speed

Justification for NFR-12 (D-61):

- **Problem size.** NFR-10 targets about one million unknowns. With first-order elements, a tetrahedral mesh has about 5–6 tetrahedra per node and about 1.2 edges per tetrahedron. One million unknowns is therefore about 0.85 million tetrahedra for edge-element problems (magnetics), and about 5–6 million for node-based problems (electrostatics). The largest meshes to read are about 6 million tetrahedra.
- **File size.** Measured with Gmsh 4.15 in milestone 0 (a coil above a plate): 334,853 tetrahedra took 14.2 MB in ASCII and 15.3 MB in binary, so about 45 MB per million tetrahedra in either encoding.
- **Budget.** Solving a million unknowns is expected to take minutes (D-22). Reading the mesh should be a small fraction of that: under about 5% of a 3–5 minute solve is 10–15 s for the largest (6 million) mesh. 2 s per million tetrahedra gives 12 s for that mesh in binary. (D-112 drops the binary target: 10 s per million in ASCII gives 60 s for the largest mesh, but the measured reader is about ten times faster, see below.)
- **Feasibility (original estimate, before D-112).** Binary reading is mostly copying fixed-size records (45 MB per million tetrahedra), which a single pass can do far faster than 2 s even from an ordinary SSD; the margin covers checks such as volume signs and group membership. ASCII needs every number parsed from text; a single-pass parser using `std::from_chars` typically runs at 100 MB/s or more, so 45 MB per million takes well under 10 s. ASCII is meant for small meshes and fixtures, so its looser target is acceptable.
- **Measurement (D-112).** The ASCII reader turned out far faster than this estimate: about 0.85 s per million tetrahedra in a Release build (436,971 tetrahedra in 0.36–0.40 s on a 4-core container), and Gmsh's binary 4.1 file was about 9% larger than its ASCII one. Binary reading is therefore dropped; the milestone-8 benchmark checks the ASCII reader against the 10 s target on a runner.
- **Why a runner, not "a workstation".** A GitHub-hosted runner is a fixed, reproducible machine (4 vCPUs at the time of writing), so the benchmark can check the target in CI. A typical workstation is faster.

### Validation & verification

- Every physics feature has tests against analytical solutions (NFR-7). Candidate benchmarks: charged sphere, coaxial cable, infinite straight wire, circular current loop, conducting sphere in an alternating field, skin depth in a conducting half-space.
- Each benchmark states its error tolerance and checks that the error decreases as the mesh is refined.
- A test shows the error caused by the air box falling as the box grows (D-34).
- PRs run validation on coarse meshes on every push; the rigorous tests run full refinement studies nightly on changed branches and on demand, and must pass before merging (D-38, D-50, D-51).
- Validation meshes are generated in CI from committed `.geo` scripts and cached (D-47).
- Before its release, every solver milestone has an assumptions and limits table in its design, checks the backward error of its linear solves, and publishes a documentation page with its formulation, assumptions, benchmarks and measured results, tied to a commit and CI run (D-144).

## Architecture

- **Core libraries** (namespace `ets`), with no dependency on the simulator (NFR-3):
  - `ets::core`: mesh data structures and invariants, `.msh` reading, the box mesh generator, the mesh–scenario check and `.vtu` writing (see [Mesh data model](#mesh-data-model));
  - `ets::physics`: materials and field formulations;
  - `ets::solvers`: assembly and linear solves.
- **Simulator** `ets-sim`: a command-line tool built on the core (FR-9).
- **Meshing**: Gmsh, run as a separate program (D-21). Physical group names link a mesh to its scenario (D-35).
- **Errors**: the public API throws exceptions for invalid input (D-36).

Repository layout (D-37):

```
include/ets/{core,physics,solvers}/   public headers
src/{core,physics,solvers}/           implementation, plus generated-file templates (*.in)
apps/ets-sim/                          command-line simulator (milestone 8)
tests/unit/<library>/                  fast unit tests, one <ClassName>Test.cpp per source file
tests/integration/                     end-to-end chains across slices (D-111)
tests/validation/                      analytical benchmarks (NFR-7; from milestone 3)
tests/support/                         test-only helpers shared by the test executables
tests/fixtures/                        test inputs and reviewed expected outputs (D-116)
benchmarks/                            performance benchmarks (NFR-10; milestone 9)
examples/                              sample meshes, scenarios, Gmsh scripts
cmake/                                 CMake modules: compiler options, dependencies, install
docker/render/                         the rendering image for the rigorous tests (D-117)
docs/                                  Doxygen config and main page
docs/reference/                        reference data and their assessments (D-128)
tools/                                 project tooling (the coverage gate)
```

Directories marked with a milestone don't exist yet.

## Technical plan

- C++20, built with CMake, published as a CMake package (D-10).

### Approved dependencies

Each library must be recommended, described and approved before use (D-6). Only the libraries below are approved.

| Library | Purpose | Used by | License | Approved |
|---|---|---|---|---|
| [Eigen](https://eigen.tuxfamily.org) | Dense and sparse linear algebra; built-in iterative and direct sparse solvers | Core libraries | MPL-2.0 (unmodified use is fine under Apache-2.0) | 2026-11-24 |
| [GoogleTest](https://github.com/google/googletest) (incl. GoogleMock) | Unit, parameterised and validation tests | Tests only | BSD-3-Clause | 2026-11-24 |
| [toml++](https://github.com/marzer/tomlplusplus) | Parsing TOML scenario files | `ets-sim` only | MIT | 2026-11-24 |
| [CLI11](https://github.com/CLIUtils/CLI11) | Command-line options and subcommands | `ets-sim` only | BSD-3-Clause | 2026-11-24 |
| [Google Benchmark](https://github.com/google/benchmark) | Timing assembly and solve phases (NFR-10) | `benchmarks/` only | Apache-2.0 | 2026-11-24 |

Tools and compiler features (not linked libraries): Gmsh (separate program, D-21; pinned in the CI image, D-158), ParaView (separate program, rendering and field-reading tests only, D-116, D-155), OpenMP (compiler feature, D-27), Doxygen (D-23), clang-tidy and clang-format (D-9), llvm-cov (D-7).

Services:

- [Renovate](https://github.com/apps/renovate) for dependency update PRs (D-44), approved 2026-11-24.
- [shields.io](https://shields.io) for rendering the coverage badge from a JSON file published with the docs (D-49), approved 2026-11-30.

## Environments

- **CI**: GitHub Actions running in a pinned Docker image with GCC 13+, Clang 17+, clang-tidy, clang-format, llvm-cov and Gmsh 4.15.2 (D-39, D-158).
  - The image is built from `.devcontainer/Dockerfile`: Ubuntu 24.04 pinned by digest, with packages pinned to a dated Ubuntu archive snapshot, so a rebuild installs exactly the same versions.
  - `.github/workflows/ci-image.yml` builds it on PRs that change it, and on `main` publishes it to `ghcr.io/zachfejes/ets-ci`, tagged with the commit and `latest`. CI workflows reference it by digest, so a new image takes effect only when a PR updates that digest.
  - A second image, `ghcr.io/zachfejes/ets-ci-render`, adds headless ParaView for the rendering test and is used only by the `rigorous` job (D-117). It is built from `docker/render/Dockerfile` on top of the main image by `.github/workflows/render-image.yml`, in the same way: built on PRs that change it, published on `main`, referenced by digest.
- **Local development**: the same image as a dev container, so builds, lint and coverage match CI.
- **Rigorous tests**: a workflow (`.github/workflows/rigorous.yml`) with a job named `rigorous` runs the CTest tests labelled `rigorous`: full refinement studies, performance benchmarks, the end-to-end rendering test and the ParaView field-reading test (D-38, D-50, D-51, D-118, D-155). It runs in the rendering image (D-117). It starts in two ways:
  - **On a PR**, by adding the `run-rigorous` label (D-74). The run is triggered by the PR, re-runs on every push while the label stays, and is what satisfies the PR's required check. Opening a PR doesn't start a run, so until the label is added the check waits and merging stays blocked; a push or a label removal without the label makes the job fail at once with a message saying to add it (D-135).
  - **On demand**, for any branch: from the Actions tab (**Run workflow**, then choose the branch). These runs don't count toward a PR's required check.
  - **Nightly**: GitHub only runs scheduled workflows from the default branch, so a separate dispatcher (`.github/workflows/rigorous-nightly.yml`, 07:17 UTC) lists all branches and starts a rigorous run for each branch whose head commit has no passed or failed `rigorous` result yet. If none has changed, nothing runs.
  - The nightly run skips commits already tested: a passed or failed run started by hand or nightly, or a passed PR run.
  - If a branch's run can't be started (for example, a branch created before `rigorous.yml` existed), the dispatcher still starts every other branch's run, then fails, naming that branch.
  - Time limit: 60 minutes (D-52).
- **Docs**: `.github/workflows/pages.yml` publishes the Doxygen output and the coverage badge data (`badges/coverage.json`) to GitHub Pages on every push to `main` (D-30, D-49).

## Engineering workflow

### Branching

- One short-lived branch per change, named `feat/…`, `fix/…`, `docs/…` or `chore/…` (D-31).
- Every change reaches `main` through a pull request, merged with a merge commit (D-99). `git log --first-parent main` lists one line per PR.

### CI gates on pull requests

Every pull request to `main` must pass these checks before it can merge (NFR-6). The checks are jobs in a CI workflow (`.github/workflows/ci.yml`), and a branch ruleset on `main` makes them required.

| Check (job name) | What it does | Fails when |
|---|---|---|
| `build-gcc`, `build-clang` | Builds everything on Linux with a strict warning set treated as errors (D-8) | Any error or warning |
| `unit-tests` | Runs the full test suite, including the analytical benchmarks, with standard library assertions on (D-133) | Any test fails, or a standard library precondition is broken |
| `sanitizers` | Builds with Clang, AddressSanitizer and UndefinedBehaviorSanitizer and runs the full suite (D-133) | Any test fails, or a sanitizer reports an invalid memory access, a leak or undefined behaviour |
| `coverage` | Runs the tests with Clang source-based coverage; the coverage gate script applies exclusion markers and reports totals (D-7) | Line or branch coverage is below 100%, a marker has no reason, or a marker excludes code the tests reach |
| `lint` | Runs clang-tidy and checks formatting with clang-format (D-9) | Any issue is reported |
| `docs` | Runs Doxygen with warnings as errors (D-43) | Any public item is undocumented, or any other Doxygen warning |
| `rigorous` | Full mesh-refinement studies and performance benchmarks, from `rigorous.yml`; runs on PRs while labelled `run-rigorous`, plus nightly and on demand (D-51, D-74) | Any refinement study misses its tolerance or convergence rate, or a benchmark regresses past its threshold |

- The coverage threshold is enforced inside the workflow, not by the ruleset. The ruleset only sees whether the `coverage` check passed.
- Tests use GoogleTest. Unit and validation tests both run on every PR and count toward coverage (D-38).
- Branches must be up to date with `main` before merging (D-49). Renovate rebases its own PRs automatically.
- Ruleset setup (**Settings → Rules → Rulesets**, targeting the default branch):
  - Require a pull request before merging, with 0 required approvals. PRs opened from Claude sessions are authored as the repo owner, who can't approve their own PR; the owner merging is the approval.
  - Restrict deletions and block force pushes.
  - Require status checks to pass: `build-gcc`, `build-clang`, `unit-tests`, `sanitizers`, `coverage`, `lint`, `docs`, `rigorous`. Each job must have run at least once before GitHub offers it as a required check.
  - Because branches must be up to date (D-49), merging one PR means other open PRs must update and run `rigorous` again before they can merge.
  - Checked after milestone 0: a `rigorous` result from a run started by hand does **not** satisfy a PR's required check; only runs triggered by the PR do (D-74).
  - Require branches to be up to date before merging (D-49).
  - Optional: require code scanning results (CodeQL). Needs a CodeQL workflow, and GitHub Advanced Security on a private repo.

### Status badges

The top of `README.md` shows badges for (D-49):

- **CI**: the `ci.yml` workflow result on `main`;
- **Rigorous tests**: the latest `rigorous.yml` result on `main`;
- **Coverage**: line and branch coverage on `main`, read from a small JSON file the CI publishes with the docs to GitHub Pages and rendered by shields.io, so no extra coverage service is needed;
- **Docs**: a link to the published API documentation.

The badges were added in milestone 0.

### Dependency updates

- Renovate opens a PR for each new version of a pinned dependency, the Docker image or a GitHub Action (D-44). Update PRs pass the same gates as any other change.
- `renovate.json`: updates run weekly, only for releases at least 14 days old; GoogleTest's version and commit are updated together; the CI image digest is updated in every workflow at once.
- The Ubuntu archive snapshot date in `.devcontainer/Dockerfile` has no Renovate source, so it is bumped by hand. So is the ParaView version in `docker/render/Dockerfile`, together with its SHA-256; the rendering image's base (the main image's digest) is updated by Renovate.
- Any new library still needs explicit approval (D-6).

## Code style & conventions

### Code

- C++20 (D-10).
- Naming (D-40), enforced by clang-tidy's `readability-identifier-naming`:
  - types: `PascalCase`;
  - functions and variables: `camelCase`;
  - private members: trailing underscore, e.g. `value_`;
  - enum values: `PascalCase`, e.g. `ElementOrder::First`;
  - namespaces: lowercase, e.g. `ets::physics`;
  - macros: avoided; where unavoidable, `SCREAMING_CASE` with an `ETS_` prefix;
  - constants: `SCREAMING_CASE`.
- Formatting: clang-format, LLVM style, 100-column limit (D-40).
- Files: one main class per file, named after it in `PascalCase` (`TetrahedralMesh.hpp`, `TetrahedralMesh.cpp`), and kept as brief as possible (D-41).
- SI units, documented on every parameter and return value (NFR-9).
- Invalid input to the public API throws an exception (D-36).

### Tests

- GoogleTest (D-38), run through CTest. Labels: `unit` (fast unit tests), `integration` (end-to-end chains, D-111), `validation` (analytical benchmarks on coarse meshes, from milestone 3), `rigorous` (full refinement studies, benchmarks, and the rendering and ParaView field-reading tests, D-51, D-74, D-118, D-155). `unit`, `integration` and `validation` run on every PR and count toward coverage.
- Test-first, one behaviour per test, named after the behaviour; tests check exact exception types and reasons, not just that something throws (`tdd` and `testing` skills, D-98, D-101).
- One `<ClassName>Test.cpp` per source file, in `tests/unit/<library>/`. Chains that span several slices go in `tests/integration/`.
- Input files and reviewed expected outputs live in `tests/fixtures/<kind>/` (`mesh/`, `vtu/`, `render/`), each small enough to review. A golden file that can't be read by eye (binary) is built by a committed script, and the script is what gets reviewed (D-114). Reference images change only through the `update-render-reference` target and are reviewed side by side (D-118).
- Shared test-only helpers live in `tests/support/`: `ScratchDirectory` (a per-test temporary directory) and `VtuTestReader` (reads `.vtu` files back without an XML library, D-111). They are not part of the installed library.
- Coverage is 100% of lines and branches, with exclusions marked in the source and justified (D-7).

### Rendering test: hang at exit

Recorded as D-145.

**Symptom.** Sometimes `RenderBox.MatchesReference` printed `RENDER TEST PASSED` and then ran until CTest killed it at the 300 s timeout, failing the `rigorous` check. The rendered image always matched (0 differing pixels). Before the fix it happened in 4 of 28 CI runs, on any branch: a nightly run on main on 2026-12-17 and three runs on the electrostatics design PR on 2026-12-18. Otherwise the test takes about 3 s.

**Cause.** `pvbatch` hangs while the process exits, after the script has finished. A diagnostic run in the rendering image (run 50354194139, branch `chore/render-hang-diagnostics`) repeated the test's command 80 times with output to a pipe, as under CTest. For every run still going after 30 s, it captured gdb stacks, threads and open files. Six runs hung, all with the same stack in `pvbatch-real`'s main thread:

```
exit() → __cxa_finalize                    the C library runs global destructors
  → vtkProcessModule::~vtkProcessModule    ParaView's session singleton, a static object
    → vtkSMSession, vtkPVSessionCore, vtkSIProxy destructors
      → vtkPVRenderView::~vtkPVRenderView  the script's render view, still alive at exit
        → vtkOpenGLRenderWindow::ReleaseGraphicsResources
          → OSMesaMakeCurrent → st_framebuffers_purge
            → futex_wait                   waits forever on a lock inside Mesa
```

ParaView leaves the render view to be destroyed by a static destructor during `exit()`. Releasing its OpenGL resources at that point calls into Mesa, the software OpenGL library used for off-screen rendering, while the process is shutting down, and Mesa waits on a lock that is never released. No process held the output pipe open, which rules out a stray child process as the cause.

What has not been proven is which thread should have released the lock. At the time of the hang no Mesa rendering threads were left, only ParaView's TBB and OpenMP worker threads. That fits Mesa's own exit-time cleanup having run first, with the outcome depending on the order and timing of the two cleanups, hence the intermittency. Confirming it would need a Mesa build with debug symbols.

**Fix and why it works.** The script ends with `os._exit(status)`. That ends the process at once, without `exit()`, so the global destructors, and with them the hanging code path, never run. Before that, it flushes Python's output streams and the C library's (`fflush(NULL)` through `ctypes`), because `os._exit` would otherwise discard buffered output. Nothing the test needs is lost: the rendered and difference images are written and closed, the result line is printed, and with `--update-reference` the copy has finished. The exit status is kept, and CTest decides pass or fail from the `RENDER TEST PASSED` line anyway.

**Evidence.** In the same diagnostic run, 80 more repetitions with `os._exit` had no hangs, and a second run (50367836554) of the final script, including the `fflush`, had none in 80 either (mean 2.2 s, longest 2.5 s). That's 6 hangs in 80 runs before against 0 in 160 after. If the fix made no difference, all six hangs falling in the unfixed group would have a probability of about 0.001 (Fisher's exact test, one-sided). Since #41 merged, every CI run of the test has passed in about 3 s.

**Alternatives not taken.** Deleting the view and disconnecting the session explicitly before the script ends would release the OpenGL resources while everything is intact and keep a normal exit, but it is untested and would need the same repeated-run evidence. Reporting the hang to Kitware (ParaView) or Mesa remains an option. If a later ParaView version fixes it, D-145 can be revisited with a new repeated run.

### Copy and docs

- Every public item has a Doxygen comment; the `docs` check fails on any warning (D-43). Comments state units (NFR-9), what is checked and what is thrown, and physics code states its equations in LaTeX (NFR-5).
- Comments cite decisions and requirements by ID (D-…, FR-…, NFR-…); this file is included in the generated docs so the IDs can be looked up.
- No class diagrams for now (D-115); the [Mesh data model](#mesh-data-model) section describes the public types.
- Error messages name the item or argument, its location (file and line, or field and index) and what is wrong, and say how to fix it where the fix is known.
- Prose in plain English, short sentences; SI units with a space before the unit (`0.36 s`).

## Milestones

Each milestone is a set of PRs, each one test-first.

0. ✅ **Foundations.** Add C++ references to the `tdd` and `testing` skills; a project `CLAUDE.md` with the build, test and coverage commands and the coverage exclusion marker convention (D-7); CMake skeleton; CI with all six per-push gates; rigorous-test workflow, nightly and on demand (D-50, D-51); README status badges (D-49); pinned Docker image and dev container; ruleset updated with the seven required checks and the up-to-date requirement. No physics.
1. ✅ **Mesh in, results out.** Read `.msh` v4.1 with physical groups; validate meshes against scenarios (D-35); write `.vtu`; tiny mesh generator for test shapes. Requirements FR-11 to FR-14 and NFR-12; built in seven planned slices, six of them delivered and one dropped (D-72, D-112):
   1. ✅ Mesh types and `TetrahedralMesh` invariants (`Error`, `MeshValidationError`; `MeshFormatError` moves to slice 3, D-75).
   2. Box generator, in three PRs (D-84): 2a layers and named faces ✅; 2b rotation and translation ✅; 2c node perturbation ✅.
   3. ✅ ASCII `.msh` reader, with `MeshFormatError`.
   4. ✅ Mesh–scenario check (`checkMeshAgainstScenario`, `ScenarioMismatchError`).
   5. ✅ ASCII `.vtu` writer (`writeVtu`), with end-to-end tests under the `integration` label (D-102 to D-111).
   6. ~~Binary `.msh` reader.~~ Dropped (D-112).
   7. ✅ Binary `.vtu` writer (`VtuEncoding::Binary`, raw appended data; D-113, D-114).
2. ✅ **Materials.** Linear isotropic and anisotropic materials, with frequency and temperature dependence by formula or table. Requirements FR-1, FR-2 and FR-8; designed in [Material data model](#material-data-model) (D-119 to D-126) and built in four slices (D-127):
   1. ✅ `ets::physics` library and `Tensor3` with passivity checks.
   2. ✅ `PropertyModel` (constant and formula), `Material`, `Material::vacuum`.
   3. ✅ Property tables, and separate static values per property (`withStatic`, D-131).
   4. ✅ `OperatingPoint` and `MaterialAssignment`, with an integration test writing σ to `.vtu` as a tensor field (D-134).
3. **Electrostatics.** Nodal FEM; validated against a charged sphere and a coaxial cable; capacitance. **Release 0.1.** Requirements FR-3 and the capacitance part of FR-10; designed in [Electrostatics design](#electrostatics-design) (D-137 to D-144) and built in seven slices (D-137, D-146, D-153, D-156, D-157):
   0. Design (this section and its decisions).
   1. ✅ Fixed-potential solve end to end (D-146): `ets::solvers` library, Eigen (D-150), the first-order element, assembly with per-element coefficients, fixed-node elimination, the LDLᵀ solve with the backward-error check (D-144, D-149) and its measured values recorded, and the patch test; `solveElectrostatics` with `FixedPotential` surfaces (D-147, D-148, D-151).
   2. ✅ `Natural` surfaces (D-152).
   3. ✅ E, D and stored energy (D-153).
   3b. ✅ φ, E and D written to `.vtu` (D-153, D-154).
   4. ✅ The charge on every fixed-potential surface (D-156).
   4b. ✅ The capacitance matrix (D-141, D-156, D-157).
   5. Analytical validation benchmarks (D-143, plus the two-layer spheres of D-144 and the anisotropic ellipsoids of D-158) and refinement studies, in six PRs (D-158):
      - 5a. Gmsh in the CI images and the `.geo` → `.msh` build rules (three PRs: CI image; rendering image and CI digests; rigorous digest and build rules).
      - 5b. Concentric spheres, with the shared benchmark tools.
      - 5c. Two-layer spheres and the coaxial section.
      - 5d. Sphere in an air box.
      - 5e. Anisotropic concentric ellipsoids.
      - 5f. The *Electrostatics: formulation, assumptions and validation* documentation page (D-144).
   6. Release 0.1: CHANGELOG capabilities, version, tag; the validation page checked against the release's CI run.
4. **Steady current flow.** Conduction in conductors; resistance.
5. **Magnetostatics.** Edge elements with a tree–cotree gauge; validated against an infinite wire and a current loop; inductance.
6. **Eddy currents.** Time-harmonic A–V; fields over one period; frequency sweeps; impedance; power loss; validated against skin depth and a conducting sphere.
7. **Material library.** Built-in materials kept as versioned data files, each entry giving either tables or formulas and recording where its values come from (D-136): source with DOI and the table or equation used, measurement conditions, validity range, uncertainty where given, and caveats. First contents: vacuum, common conductors and dielectrics, and Gabriel's tissue dispersion models. Results record which entries and library version a run used.
8. **Simulator.** `ets-sim` with TOML scenarios naming library materials; code-built geometry via Gmsh.
9. **Performance.** Benchmarks toward one million unknowns; preconditioner decision (D-32).

Releases: 0.x at milestone boundaries; 1.0 when FR-1 to FR-10 are implemented and validated (D-46).

## Open questions

- **How Gmsh is used.** Gmsh is GPL-2.0-or-later. Linking its API into the library would make the combined work GPL, which conflicts with Apache-2.0 (D-12). Using Gmsh only as a separate tool, with the library reading `.msh` files itself, avoids linking.

- **Displacement current in tissue.** D-2 leaves out displacement current. For tissue, the ratio ωε₀εᵣ/σ is 0.1–0.3 in brain and bone from about 1 kHz to 1 MHz, and above 1 in dry skin from a few kHz (see the [scalp-to-brain assessment](docs/reference/scalp-to-brain-layers-em-properties.md)). Tissue solves in that range need the complex conductivity σ + jωε₀εᵣ in the steady-current and time-harmonic formulations. The material model already supplies σ and εᵣ separately (D-119), so only the formulations change. Decide before milestone 4.
- **Per-element anisotropy.** One global-frame tensor per material (D-122) covers flat layered models, but white-matter fibre tracts (from diffusion MRI) and a curved skull need the tensor's orientation to vary per element. Decide whether this moves from Future ideas into v1, and if so at which milestone.
- **Built-in tissue models in scenario files.** Scenario files can't hold C++ formulas (D-123). Candidates for named models in the material library (milestone 7, D-136): Gabriel's four-term Cole-Cole dispersion (14 parameters, giving εᵣ(f) and σ(f) together; valid 10 Hz to 100 GHz, unreliable below about 1 MHz) and a linear temperature coefficient, σ(T) = σ_ref (1 + α (T − T_ref)). Relates to D-1, which leaves dispersion models for later.
- **Unseen nightly failures.** The rendering test hung on the nightly run on main on 2026-12-17 (D-145) and nobody noticed, because a failed nightly run isn't reported anywhere a person looks. Options: open an issue automatically when a nightly run fails, or send a notification.

## Future ideas

- Biological tissue: layered tissue models, published tissue property data, dispersion models.
- Coupled electro-thermal and bioheat simulation (computed temperature).
- Nonlinear materials.
- Hall effect and other non-symmetric materials in the solvers: an applied static bias field, a non-symmetric solver path (BiCGSTAB or GMRES, LU) and a validation case such as a Hall bar (D-120). A Hall term driven by the computed field is nonlinear.
- Anisotropy oriented per element (fibre directions), instead of one global-frame tensor per material (D-122).
- Lumped circuit elements coupled to the field model.
- Floating conductors in electrostatics and conduction: an isolated conductor at one unknown potential, with zero net charge (or zero net current); a constraint added to the terminal machinery (D-138, D-139).
- Superconductors. Electrostatically a superconductor is an equipotential conductor, so it needs nothing beyond terminals and floating conductors. The rest is more demanding:
  - *Steady current:* σ is infinite, which can't be put in the matrix; the region becomes an equipotential constraint, the same mechanism as a floating conductor, rather than a very large σ, which ruins conditioning.
  - *Magnetics:* the Meissner effect expels B within the London penetration depth (about 50–500 nm), far below any mesh size, so the surface becomes a boundary condition (B · n = 0, or a surface impedance jωμ₀λ for AC) rather than a meshed material: a new surface-condition type (D-138), shared with perfect conductors and good conductors whose skin depth is too thin to mesh.
  - *Topology:* a superconducting ring keeps its trapped flux and can carry a persistent current, so multiply connected superconductors need a global flux constraint per hole (cohomology or cuts), beyond the tree–cotree gauge (D-33).
  - *Linear AC (two-fluid model):* the complex conductivity σ₁ − j/(ωμ₀λ²) is equivalent to a negative permittivity, which D-121 rejects; D-121 would need a per-formulation passivity rule (Re σ ≥ 0 rather than εᵣ positive definite).
  - *Real type-II behaviour:* a strongly nonlinear, hysteretic E–J power law with a critical current depending on B and T, and quench when T, J or B exceeds its critical value. That needs nonlinear (Newton) and time-domain solves, usually an H or T–A formulation, and electro-thermal coupling (D-138 rule 3).

  Relevant to tissue work through MRI magnets and the SQUID sensors of magnetoencephalography.
- Higher-order (curved) elements.
- Full-wave electromagnetics and time-domain transient solves.
- 2D and rotationally symmetric solvers for speed.
- Python bindings (e.g. via nanobind).
- Package-manager listings (vcpkg, Conan).
- macOS and Windows CI.
- An interactive viewer or GUI.
- GPU acceleration (e.g. CUDA, HIP, SYCL or OpenMP offload; GPU sparse solvers) as an alternative back end behind the solver and assembly interfaces (D-27).
