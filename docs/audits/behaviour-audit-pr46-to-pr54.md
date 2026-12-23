# Behaviour audit: PRs #46 to #54

Date: 2026-12-23, on `main` at bb93265. Development was paused for this audit at the owner's request, after it was found that some slices from #46 onwards wrote several tests before implementing them, instead of one Red → Green → Refactor cycle per behaviour (D-161). PR #54 was redone cycle by cycle before the audit. This audit asks whether the behaviours added by the other PRs are each protected by a test that fails, on an assertion, when the behaviour breaks.

## Summary

- **60 mutants** across #46, #47, #49 and #50.
  - 55 are killed by at least one test failing on an assertion.
  - 2 are killed only by an out-of-range read that the checked build reports every time; no test could fail on an assertion first (F1).
  - 2 survive and are equivalent mutants: they can't change any result (F2).
  - 1 was killed only by a crash because a test had two cases. That test is now split, and the mutant fails on an assertion (F3, commit 28de656).
- One behaviour was protected only by tests from later PRs. It now has a direct test (O1).
- One configuration message was unclear. Fixed in #58 (O2).
- **No behaviour was found unprotected.** The batch-written tests still pin each behaviour down. What the process deviation lost was the evidence that each test failed before its code was written, not the tests' strength.

## Method

1. Each PR's behaviours were listed from its diff and its tests.
2. For each behaviour, one or more named mutations were applied to the source, one at a time. Each was a realistic defect: a wrong sign, a dropped factor, a wrong index, a missing step, a missing check, an off-by-one.
3. After each mutation, the `clang` preset was rebuilt and all three test executables were run (`ets_unit_tests`, `ets_integration_tests`, `ets_validation_tests`), each under `timeout 300`. The source was restored after every run.
4. Every failing test was classified:
   - **assertion**: a GoogleTest expectation failed;
   - **exception**: an uncaught exception;
   - **crash**: the process aborted.
5. A crash ends the whole executable and hides later tests. So mutants killed only by a crash were rerun with every test in its own process, and in the `sanitizers` build.
6. A mutant that survived was examined to decide whether it is equivalent (no input can tell it apart) or a gap.

The validation executable's refinement studies (label `rigorous`) were not run for each mutant: they take minutes, and every non-equivalent mutant was already killed by faster tests.

## Results by PR

### #46: E, D and stored energy

| Mutant | Change | Result | Assertion failures: own tests / all tests | Example failing test, or note |
|---|---|---|---|---|
| 46-F1 | potentials read from the next corner | killed | 7 / 17 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-F2 | E = +grad(phi) | killed | 6 / 14 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-F3 | E components x and y swapped | killed | 6 / 15 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-F4 | E z component dropped | killed | 7 / 17 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-F5 | D = E (permittivity ignored) | killed | 6 / 13 | `ElectrostaticSolver.GivesTheDisplacementOfEachTetrahedronFromItsPermittivityTensor` |
| 46-F6 | D uses the first tetrahedron's permittivity | killed | 2 / 2 | `ElectrostaticSolver.GivesEachLayerOfASeriesDielectricItsOwnFieldAndTheSameDisplacement` |
| 46-F7 | energy without the 1/2 | killed | 2 / 5 | `ElectrostaticSolver.GivesTheStoredEnergyOfASeriesCapacitor` |
| 46-F8 | energy without the volume | killed | 2 / 5 | `ElectrostaticSolver.GivesTheStoredEnergyOfASeriesCapacitor` |
| 46-F9 | energy density E.E (permittivity dropped) | killed | 2 / 5 | `ElectrostaticSolver.GivesTheStoredEnergyOfASeriesCapacitor` |
| 46-F10 | energy density drops the z term | killed | 2 / 5 | `ElectrostaticSolver.GivesTheStoredEnergyOfASeriesCapacitor` |
| 46-F11 | energy keeps only the last element | killed | 2 / 5 | `ElectrostaticSolver.GivesTheStoredEnergyOfASeriesCapacitor` |
| 46-F12 | energy never stored (always 0) | killed | 2 / 5 | `ElectrostaticSolver.GivesTheStoredEnergyOfASeriesCapacitor` |
| 46-F13 | fields of the first tetrahedron only (loop count 1) | crash only | 0 / 0 | checked build: libstdc++ `__n < this->size()` in `SurfaceCharges` (see F1 below) |
| 46-G1 | gradient skips corner 0 | killed | 8 / 18 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-G2 | gradient uses corner 0's value at every corner | killed | 8 / 18 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-G3 | gradient sum drops z | killed | 7 / 17 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-G4 | element built from corners in the wrong order | killed | 7 / 17 | `ElectrostaticSolver.GivesTheElectricFieldOfEachTetrahedron` |
| 46-W1 | fields never computed | crash only | 0 / 0 | checked build: libstdc++ `__n < this->size()` in `SurfaceCharges` (see F1 below) |

### #47: fields for `.vtu`

| Mutant | Change | Result | Assertion failures: own tests / all tests | Example failing test, or note |
|---|---|---|---|---|
| 47-V1 | potential field misnamed | killed | 3 / 3 | `ElectrostaticVtuFields.WritesThePotentialAsAScalarAtEachNode` |
| 47-V2 | potential written per cell | killed | 1 / 1 | `ElectrostaticVtuFields.WritesThePotentialAsAScalarAtEachNode` |
| 47-V3 | electric field misnamed | killed | 3 / 3 | `ElectrostaticVtuFields.WritesTheElectricFieldAsAVectorInEachTetrahedron` |
| 47-V4 | electric field written per point | killed | 1 / 1 | `ElectrostaticVtuFields.WritesTheElectricFieldAsAVectorInEachTetrahedron` |
| 47-V5 | displacement misnamed | killed | 3 / 3 | `ElectrostaticVtuFields.WritesTheDisplacementAsAVectorInEachTetrahedron` |
| 47-V6 | displacement written per point | killed | 1 / 1 | `ElectrostaticVtuFields.WritesTheDisplacementAsAVectorInEachTetrahedron` |
| 47-V7 | displacement takes the electric field's values | killed | 3 / 3 | `ElectrostaticVtuFields.WritesTheDisplacementAsAVectorInEachTetrahedron` |
| 47-V8 | components flattened y, x, z | killed | 4 / 4 | `ElectrostaticVtuFields.WritesTheElectricFieldAsAVectorInEachTetrahedron` |
| 47-V9 | z component written as 0 | killed | 4 / 4 | `ElectrostaticVtuFields.WritesTheElectricFieldAsAVectorInEachTetrahedron` |
| 47-V10 | electric field declared with 1 component | killed | 1 / 1 | `ElectrostaticVtuFields.WritesTheElectricFieldAsAVectorInEachTetrahedron` |
| 47-V11 | displacement field omitted | killed | 3 / 3 | `ElectrostaticVtuFields.WritesTheDisplacementAsAVectorInEachTetrahedron` |
| 47-V12 | fields in another order (displacement first) | killed | 3 / 3 | `ElectrostaticVtuFields.WritesThePotentialAsAScalarAtEachNode` |

### #49: surface charges

| Mutant | Change | Result | Assertion failures: own tests / all tests | Example failing test, or note |
|---|---|---|---|---|
| 49-C1 | reaction sign flipped | killed | 3 / 10 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C2 | reaction without the element volume | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C3 | reaction drops the z term | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C4 | reaction uses the first tetrahedron's D | killed | 1 / 7 | `ElectrostaticSolver.GivesChargesThatBalanceAndAccountForTheStoredEnergy` |
| 49-C5 | reaction from the next corner's gradient | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C6 | triangle area without the 1/2 | survived | 0 / 0 | equivalent mutant (see F2 below) |
| 49-C7 | triangle area drops n.z | killed | 1 / 1 | `ElectrostaticSolver.GivesZeroChargeOnEveryFixedSurfaceWhenAllAreGrounded` |
| 49-C8 | Natural surfaces also get a charge entry | killed | 3 / 13 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C9 | node area not summed (last triangle wins) | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C10 | each node gives its whole reaction to every triangle | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C11 | equal shares instead of area shares (1/3 of the reaction) | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-C12 | charge loop starts at triangle 1 | killed | 0 / 3 | before the fix: killed only by later PRs' tests; after it, `ElectrostaticSolver.CountsTheChargeOfTheMeshsFirstBoundaryTriangle` fails on an assertion (see O1 below) |
| 49-C13 | only the triangle's first node contributes | killed | 3 / 11 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |
| 49-W1 | charges never computed | killed | 4 / 10 | `ElectrostaticSolver.GivesEachPlateOfAParallelPlateCapacitorItsCharge` |

### #50: capacitance matrix

| Mutant | Change | Result | Assertion failures: own tests / all tests | Example failing test, or note |
|---|---|---|---|---|
| 50-M1 | entries stored transposed | survived | 0 / 0 | equivalent mutant (see F2 below) |
| 50-M2 | terminal driven at 2 V | killed | 3 / 4 | `CapacitanceMatrix.GivesTheMatrixOfAParallelPlateCapacitorInTerminalOrder` |
| 50-M3 | other terminals left floating at the driven voltage | killed | 3 / 3 | `CapacitanceMatrix.GivesTheMatrixOfAParallelPlateCapacitorInTerminalOrder` |
| 50-M4 | row read from the column terminal | killed | 3 / 3 | `CapacitanceMatrix.GivesTheMatrixOfAParallelPlateCapacitorInTerminalOrder` |
| 50-M5 | only the first column solved | killed | 3 / 3 | `CapacitanceMatrix.GivesTheMatrixOfAParallelPlateCapacitorInTerminalOrder` |
| 50-M6 | empty terminal list accepted | killed | 1 / 1 | `CapacitanceMatrixValidation.RejectsAnEmptyListOfTerminals` |
| 50-M7 | duplicate terminal accepted | killed | 1 / 1 | `CapacitanceMatrixValidation.RejectsATerminalListedTwice` |
| 50-M8 | terminal with another condition accepted | killed | 1 / 1 | `CapacitanceMatrixValidation.RejectsATerminalThatAlsoHasAnotherCondition` |
| 50-M9 | non-zero reference voltage accepted | killed | 4 / 4 | `NonZeroVoltages/CapacitanceMatrixReferenceVoltage.RejectsAReferenceSurfaceThatIsNotAtZeroVolts/0` |
| 50-M10 | reference check skips negative voltages | killed | 2 / 2 | `NonZeroVoltages/CapacitanceMatrixReferenceVoltage.RejectsAReferenceSurfaceThatIsNotAtZeroVolts/1` |
| 50-M11 | at(): entry-count check removed | killed | 1 / 1 | `CapacitanceMatrix.RejectsALookupWhenTheEntriesDoNotMatchTheTerminals` |
| 50-M12 | at(): index check off by one (allows == count) | killed (after fix) | 1 / 1 | before the fix: crash only; after it, `CapacitanceMatrix.RejectsAColumnIndexOutOfRange` fails on an assertion (see F3 below) |
| 50-M13 | at(): row-major index uses column*count | killed | 2 / 2 | `CapacitanceMatrix.GivesAnEntryByRowAndColumnIndex` |
| 50-M14 | at(name): returns index 0 for every name | killed | 1 / 1 | `CapacitanceMatrix.GivesAnEntryByRowAndColumnTerminalName` |
| 50-M15 | at(name): missing name not rejected (uses end index) | killed | 1 / 1 | `CapacitanceMatrix.RejectsANameThatIsNoTerminal` |
| 50-M16 | join without separator | killed | 1 / 1 | `CapacitanceMatrix.RejectsANameThatIsNoTerminal` |

### #48, #51, #52, #53 and #54

- **#48** added the ParaView field-reading test (`tests/render/`). It needs `pvbatch`, which exists only in the rendering image (`docker/render/`) and in CI's rigorous run, not in this environment, so it was not mutated here. Its C++ part writes the files that #47's code produces, and #47's mutants are all killed by the unit and integration tests above.
- **#51 to #53** changed CI images, digests and the `.geo` → `.msh` build rules, with no library behaviour. The Gmsh configuration checks were tried by hand: a wrong Gmsh version and a missing executable each stop configuration with an error, and `-DETS_BUILD_VALIDATION_TESTS=OFF` configures without Gmsh (see O2).
- **#54** was redone cycle by cycle before this audit. Each of its cycles was shown red against a named mutation (M1 to M8, listed in its commit messages).

## Findings

**F1. Fields never computed, or computed for the first tetrahedron only (46-W1, 46-F13): killed by the checked build, not by an assertion.** With either mutation, every solve reads `solution.displacement[index]` past its end inside `detail::surfaceCharges`. Two checks report it deterministically, with the same message (`stl_vector.h:1147 … Assertion '__n < this->size()' failed`):
- the `clang` preset's libstdc++ assertions (`_GLIBCXX_ASSERTIONS`, D-133; the `gcc` preset turns them on too);
- the `sanitizers` build.

The solve aborts before it returns, so no test can see its result and fail on an assertion instead. `GivesTheElectricFieldOfEachTetrahedron` already asserts one field per tetrahedron (`ASSERT_EQ(solution.electricField.size(), …)`) and would catch the defect if the solve returned. Under the testing skill's rule this kill counts. In an unchecked Release build the read would be undefined behaviour, which is why the checked presets are required in CI. No change.

**F2. Two equivalent mutants (49-C6, 50-M1).**
- **49-C6** doubles every triangle's area. Areas are used only in the share Aₜ / Σ Aₜ′ of a node's reaction (D-156), so a common factor cancels exactly.
- **50-M1** stores the capacitance matrix transposed. The matrix is symmetric: each entry is a reaction of the symmetric stiffness matrix, and `GivesASymmetricMatrixWithPositiveDiagonalAndNegativeCoupling` checks that to the solver's accuracy. Transposing it can change entries only at round-off level, below every test tolerance.

Neither is a gap. A single area scaled by itself (49-C7, which drops a component of the normal) is killed.

**F3. A test with two cases hid a broken column check (50-M12). Fixed.** `RejectsARowOrColumnIndexOutOfRange` called `at(3, 0)` and then `at(0, 3)`. With the range check mutated to `index > count`, `at(3, 0)` reads `entries[9]` of 9 and aborts, so the column case never ran. On its own, the column case fails on an assertion, because `at(0, 3)` returns `entries[3]` without throwing. The test is now two tests, `RejectsARowIndexOutOfRange` and `RejectsAColumnIndexOutOfRange`. Under the mutation the column test fails with "does not throw any exception", and the row test is still reported by the checked build. This is the only code change from the audit; it is test-only.

## Observations

**O1. #49's own tests didn't catch a charge loop that skips the first boundary triangle (49-C12). Fixed.** The mutant was killed on assertions by three later tests:
- `CapacitanceMatrix.GivesTheChargesAndEnergyOfASolveAtArbitraryVoltages`;
- `CapacitanceMatrix.GivesASymmetricMatrixWithPositiveDiagonalAndNegativeCoupling`;
- `ConcentricSpheres.ChargesOnTheTwoSpheresBalance`.

In #49's own meshes, the first boundary triangle lies on a `Natural` face or carries no charge, so skipping it changes nothing. The behaviour was protected only because of where later meshes put their first triangle. At the owner's request, `ElectrostaticSolver.CountsTheChargeOfTheMeshsFirstBoundaryTriangle` now solves the parallel-plate capacitor on the patch test's slab, whose only surfaces are its plates, so its first boundary triangle lies on the charged plate `zmin`; the test asserts that precondition. Under the mutation, `zmin`'s charge comes out 5.6% short and the test fails on its assertion.

**O2. A missing Gmsh path gave a vague error. Fixed.** `-DETS_GMSH_EXECUTABLE=/nonexistent/gmsh` stopped configuration, as it should, but the message read `/nonexistent/gmsh is Gmsh "", but the validation tests need Gmsh 4.15.2`. The empty version came from a command that could not run. `find_program` failing is handled separately and clearly. Fixed in #58: a failed run of `gmsh -version` now gets its own message, naming the result and the program's error output.

## Limitations

- The mutants are chosen by hand, so they cover the defects judged realistic, not every possible change. No mutation-testing tool is approved (D-6).
- #48's ParaView check was not run (see above).
- One machine and compiler (Clang 18, Debug, `clang` preset), with crash-only kills rechecked in the `sanitizers` build.
- The mutation scripts were scratch tools and are not committed. Each mutant is described in the tables above, and the exact changes can be reconstructed from them.
