# ets: project instructions

`PROJECT.md` is the source of truth for scope, requirements (FR-/NFR-), decisions (D-) and milestones. Read it before starting a change. Use the `/tdd` skill for any change to application code and the `/testing` skill for any test work. Use the `/research` skill whenever a source, threshold or parameter from the literature shapes the work, and before proposing any test, benchmark or slice: it separates sources reviewed in full from those known from memory or summaries (register in `docs/references.md`), and requires a proposal's value over the existing suite to be shown first (D-170).

## Commands

All commands run from the repository root. Builds use CMake presets (`CMakePresets.json`); each preset builds in `build/<preset>/`.

| Task | Command |
|---|---|
| Configure and build (GCC) | `cmake --preset gcc && cmake --build --preset gcc` |
| Configure and build (Clang) | `cmake --preset clang && cmake --build --preset clang` |
| Run all tests | `ctest --preset clang` (or `gcc`) |
| Run one test executable, filtered | `./build/clang/tests/ets_unit_tests --gtest_filter='LibraryVersion.*'` |
| Run tests by CTest name or label | `ctest --preset clang -R '<regex>'`, `ctest --preset clang -L unit` |
| Rigorous tests (refinement studies, benchmarks, rendering and ParaView field-reading tests) | `cmake --preset clang -DETS_RIGOROUS_TESTS=ON && cmake --build --preset clang && ctest --preset clang -L rigorous -j3` (the option registers the refinement studies, whose finest solves take minutes, D-160; `-j3` runs the three studies side by side, as CI does, D-168); on a PR, add the `run-rigorous` label (required before merging). The rendering and field-reading tests need `pvbatch`, so they run only in the rendering image (`docker/render/`) |
| Update the rendering test's reference image (in the rendering image; review it in the PR) | `cmake --build --preset clang --target update-render-reference` |
| Configure without Gmsh (skips the validation tests, whose meshes Gmsh 4.15.2 makes from `.geo` scripts at build time; D-159) | `cmake --preset clang -DETS_BUILD_VALIDATION_TESTS=OFF` |
| Tests under AddressSanitizer and UndefinedBehaviorSanitizer | `cmake --preset sanitizers && cmake --build --preset sanitizers && ctest --preset sanitizers` |
| Coverage gate (100% lines and branches) | `tools/coverage/run_coverage.sh` |
| Static analysis | `run-clang-tidy -quiet -p build/clang "$(pwd)/(src\|tests\|include\|apps\|examples)/"` (needs a configured `clang` build) |
| Formatting check | `clang-format --dry-run --Werror $(git ls-files '*.cpp' '*.hpp')` |
| Apply formatting | `clang-format -i $(git ls-files '*.cpp' '*.hpp')` |
| API docs (fails on any undocumented public item) | `mkdir -p build/docs && doxygen docs/Doxyfile` (output in `build/docs/html`; Doxygen won't create missing parent directories) |
| Coverage gate script's own tests | `python3 -m unittest discover -s tools/coverage` |
| Convergence plot script's tests, and redrawing the validation page's plots | `python3 -m unittest discover -s tools/docs`; `tools/docs/draw_validation_plots.sh` |
| Run and check the two-sphere example, and redraw its picture (D-173) | `ctest --preset clang -R TwoSpheresExample`; then `tools/docs/draw_two_spheres.sh` |

Always rebuild before running tests; a stale binary gives false results.

CTest labels: `unit` (fast unit tests), `integration` (end-to-end chains such as `.msh` → `.vtu`, and the example programs' runs and checks, every PR, D-111, D-173), `validation` (analytical benchmarks on coarse Gmsh meshes, every PR; built only when `ETS_BUILD_VALIDATION_TESTS` is on, the default, which needs Gmsh 4.15.2), `rigorous` (full refinement studies, benchmarks, and the rendering and ParaView field-reading tests; on PRs while labelled `run-rigorous`, plus nightly; 60-minute budget, D-52, D-74).

Coverage needs Clang (`coverage` preset). The `gcc` and `clang` presets treat warnings as errors, matching CI, and turn on libstdc++ assertions (`_GLIBCXX_ASSERTIONS`), so an out-of-range access aborts with a message instead of being undefined behaviour (D-133). The `sanitizers` preset adds AddressSanitizer and UndefinedBehaviorSanitizer; a sanitizer report is a test failure. Run it after changing indexing, pointers or lifetimes, and for mutation checks on such code.

## Layout

```
include/ets/<library>/   public headers (installed)
src/<library>/           implementation, plus generated-file templates (*.in)
tests/unit/<library>/    unit tests, one <ClassName>Test.cpp per source file
tests/integration/       end-to-end tests chaining several parts of the library
tests/examples/          runs the example programs and checks their output (D-173)
tests/validation/        analytical benchmarks on Gmsh meshes; meshes/ holds their .geo scripts; docs/validation.md explains every check
tests/support/           test-only helpers shared by the test executables
tests/fixtures/          test input files, and reviewed expected output files
examples/                example programs using the public API, each with its Gmsh script (D-173)
cmake/                   CMake modules (compiler options, dependencies, install)
docker/render/           rendering image for the rigorous tests (CI image plus headless ParaView)
docs/                    Doxygen config and documentation pages
docs/audits/             behaviour audits: method, results and findings
docs/reference/          reference data (e.g. tissue properties) with a Markdown assessment of each; not read by the build
docs/references.md       register of every cited source and whether it was reviewed in full (D-170)
tools/                   project tooling (coverage gate; the docs' convergence plots and slice pictures)
```

Libraries: `ets::core` (target `ets_core`), `ets::physics` (target `ets_physics`, which links `ets::core`) and `ets::solvers` (target `ets_solvers`, which links `ets::physics`, and Eigen privately; D-150). Internal headers live next to their sources in `src/<library>/` (namespace `ets::detail`) and are not installed.

## Conventions

- C++20. SI units throughout, documented on every parameter and return value (NFR-9).
- Naming (D-40, D-41), enforced by clang-tidy:
  - types, enum values, template parameters: `PascalCase`;
  - functions, variables, parameters, and `const` local variables: `camelCase`;
  - private and protected members: `camelCase` with a trailing underscore (`value_`);
  - `constexpr` variables and global, static or class constants: `SCREAMING_CASE`;
  - namespaces: lowercase; macros: avoided, otherwise `SCREAMING_CASE` with an `ETS_` prefix.
- One main class per file, named after it (`TetrahedralMesh.hpp` / `TetrahedralMesh.cpp`). Keep files brief.
- Public functions throw exceptions for invalid input; internal code uses debug assertions (D-36).
- Every public item has Doxygen documentation. Physics code states the equations it implements (LaTeX, `@f$ ... @f$` or `@f[ ... @f]`) and how the code relates to them (NFR-5).
- Every new source file must be added to its CMake target.
- Refinement studies refine their coarsest Gmsh mesh by careful nesting (`ets::test::refineNested`, with every curved boundary and interface a projected surface region), never with independent meshes or Gmsh's `RefineMesh`; their criteria are D-164's (D-163, `docs/careful-nesting.md`). A heavy test may solve a symmetric part of its problem only once the reduction is proven (D-165).

## Coverage exclusions (D-7)

Exclusions are rare and need a reason. Mark them in the source:

```cpp
// ETS_COVERAGE_EXCLUDE_LINE: <reason>        excludes the line it is on
// ETS_COVERAGE_EXCLUDE_START: <reason>       excludes every line up to and
// ETS_COVERAGE_EXCLUDE_STOP                  including the STOP line
```

`tools/coverage/coverage_gate.py` applies them to llvm-cov's data. It fails on a missing reason, unpaired START/STOP, a stale marker (everything it excludes is already covered), or anything below 100% line or branch coverage. A `}` or other line left outside a block marker still counts, so wrap the whole construct.

## Dependencies

Only libraries listed under **Approved dependencies** in `PROJECT.md` may be used. Propose any new one (what it is, why, license, alternatives) and wait for approval (D-6). Pins are full commit hashes or exact versions.

## Workflow

- Claude commits its work and opens a PR for each change; the owner reviews and merges. Never push to `main`.
- One short-lived branch per change (`feat/`, `fix/`, `docs/`, `chore/`), merged through a PR with a merge commit, not squashed (D-31, D-99). Make each commit a meaningful step with a clear message; `git log --first-parent main` shows one line per PR.
- Application code is built one behaviour at a time, with one commit per Red → Green → Refactor cycle, as the `/tdd` skill requires; a slice's PR shows its cycles as commits.
- Every PR must pass the required CI checks (see `PROJECT.md`, Engineering workflow).
- Record new decisions in `PROJECT.md` in the same PR.
