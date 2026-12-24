# Mutation evidence: the two-layer spheres tests of PR #61

Date: 2026-12-24, on `main` at 69c83ef (PR #61 merged). PR #61 added the two-layer spheres benchmark's per-PR tests in one commit. The concentric spheres' tests (#54) and the coaxial section's (#62) were each added in a commit of their own, shown red against a named mutation of the solver. #61's tests check the existing solver, so each passed as written; what #61 did not record is a failure of each against a realistic defect. This audit supplies that evidence, at the owner's request, and asks whether each of the 11 tests fails on an assertion when the behaviour it covers breaks.

## Summary

- **13 mutants**: 9 in the solver and the physics library, 4 in test support (the reflection helper and the octant's rescaling).
  - 11 are killed by at least one test failing on an assertion. No kill is by an exception or a crash.
  - 2 survive: one is equivalent on any closed surface (M4a), the other on this mesh only (M4b), since its first boundary triangle carries no charge.
- **Every one of the 11 tests fails, on an assertion, against at least one named mutant** (table below).
- **One gap found and closed (F1).** If the reflection had not shared the cut planes' nodes, the octant equivalence tests would have passed while comparing the octant with eight unjoined copies of itself. A new test now requires the full shell to be one conforming mesh (commit b8679c8, this PR).
- **One correction (F2).** The coaxial section's charge-balance commit in #62 (b6ebc16) explains the survival of #54's M4 wrongly. The correction is below and in #62's description.

## Method

As in the [behaviour audit of #46 to #54](behaviour-audit-pr46-to-pr54.md):

1. Each mutation is a realistic defect, mostly #54's set (M1 to M6), plus two that only a second material can expose (L1, L2) and four aimed at the symmetry reduction (R1, R2, T1).
2. One mutation at a time was applied in a clean worktree of `main`. The `clang` preset's `ets_validation_tests` was rebuilt and run with `--gtest_filter='TwoLayer*'` (the eight benchmark tests and the three octant tests) under `timeout 300`, with GoogleTest's JSON output. The source was restored after every run.
3. Each failure was classified as an **assertion** (a GoogleTest expectation failed), an **exception** (uncaught) or a **crash** (no JSON written). All failures below are assertions.
4. Each survivor was examined to decide whether it is equivalent or a gap.

The refinement study (label `rigorous`) was not run per mutant: its own red, the interface left out of the projections, is recorded in #61.

## Mutants

| Mutant | Change | File | Result | Tests failing on an assertion |
|---|---|---|---|---|
| M1 | E = +∇φ (field sign flipped) | `src/solvers/ElectrostaticFields.cpp` | killed | 4: field; inner charge; W = ½QV; capacitance matrix |
| M2 | energy without the ½ | `src/solvers/ElectrostaticFields.cpp` | killed | 2: W = ½QV; W against ½CV²/8 |
| M3 | every fixed voltage read as 0.9 of itself | `src/solvers/FixedNodePotentials.cpp` | killed | 6: potential; nodal; inner charge; both energy tests; capacitance matrix |
| M4a | charge registration loop starts at triangle 1 | `src/solvers/SurfaceCharges.cpp` | **survived (equivalent)** | none; see below |
| M4b | charge distribution loop starts at triangle 1 (#54's M4) | `src/solvers/SurfaceCharges.cpp` | **survived (equivalent here)** | none; see below |
| M4′ | nodal reactions summed from tetrahedron 1 | `src/solvers/SurfaceCharges.cpp` | killed | 1: charge balance (off by 2.8e-16 C; tolerance 1e-10 relative) |
| M5 | capacitance terminal driven at 2 V, not 1 V | `src/solvers/CapacitanceMatrix.cpp` | killed | 1: capacitance matrix |
| M6 | ε₀ forgotten | `src/physics/MaterialProperties.cpp` | killed | 3: inner charge; W against ½CV²/8; capacitance matrix |
| L1 | every tetrahedron given the first one's material (one material) | `src/solvers/ElectrostaticSolver.cpp` | killed | 6: potential (0.434 against a bound of 0.029); field (0.450 against 0.18); nodal (0.231 against 0.039); inner charge; W against ½CV²/8; capacitance matrix |
| L2 | D computed everywhere with the first tetrahedron's permittivity | `src/solvers/ElectrostaticFields.cpp` | killed | 5: inner charge; charge balance; both energy tests; capacitance matrix |
| R1 | the mirror image stretched by 1% | `tests/support/MeshReflection.cpp` | killed | 3: the three octant tests (potentials differ by 1.4e-3 V) |
| R2 | the cut planes' nodes not shared: each gets a coincident copy | `tests/support/MeshReflection.cpp` | **survived, then killed** | none before F1; after it, the new conforming-mesh test |
| T1 | octant not rescaled (`OCTANTS = 1`) | `tests/validation/TwoLayerSpheres.hpp` | killed | 5: inner charge; W against ½CV²/8; capacitance matrix; full shell's charge and energy against eight times the octant's |

## Evidence for each test

| Test | Killed by (on an assertion) |
|---|---|
| `TwoLayerSpheres.PotentialIsCloseToTheExactPotentialInL2` | M3 (8.85e-2 against a bound of 2.9e-2), L1 |
| `TwoLayerSpheres.FieldIsCloseToTheExactFieldInL2` | M1 (1.99 against 0.18), L1 |
| `TwoLayerSpheres.NodalPotentialsAreCloseToTheExactPotential` | M3 (0.100 against 0.039), L1 |
| `TwoLayerSpheres.InnerSphereChargeIsAnEighthOfTheExactCapacitanceTimesTheVoltage` | M6, M1, M3, L1, L2, T1 |
| `TwoLayerSpheres.ChargesOnTheTwoSpheresBalance` | M4′, L2 |
| `TwoLayerSpheres.EnergyIsHalfTheInnerChargeTimesTheVoltage` | M2, M1, M3, L2 |
| `TwoLayerSpheres.EnergyIsAnEighthOfHalfTheExactCapacitanceTimesTheVoltageSquared` | M2, M3, M6, L1, L2, T1 |
| `TwoLayerSpheres.CapacitanceMatrixGivesAnEighthOfTheExactCapacitance` | M5, M1, M3, M6, L1, L2, T1 |
| `TwoLayerSpheresOctant.PotentialsEqualTheFullShellsAtTheOctantsNodes` | R1 |
| `TwoLayerSpheresOctant.FullShellsChargeIsEightTimesTheOctants` | R1, T1 |
| `TwoLayerSpheresOctant.FullShellsEnergyIsEightTimesTheOctants` | R1, T1 |
| `TwoLayerSpheresOctant.FullShellsCopiesShareTheirCutPlaneNodes` (new, F1) | R2 |

The solver mutants never fail the octant tests, and should not: a solver defect corrupts the octant and the full shell alike, and those tests check the reduction, not the solver. The reduction's own defects (R1, R2, T1) are what they catch.

## Findings

### F1: the octant equivalence tests could not tell a joined full shell from eight separate octants

With R2, `reflectAcrossPlane` gives each cut-plane node a coincident copy instead of sharing it. The "full shell" is then eight disconnected octants, each with free cut faces, and each solves exactly the octant's problem. The three equivalence tests compare the octant with that, and pass. `reflectAcrossPlane`'s own unit tests catch R2: six of them failed against it during #61's mutation check. But the equivalence tests should not depend on the helper's tests for their meaning.

**Fixed in this PR** (b8679c8): `TwoLayerSpheresOctant.FullShellsCopiesShareTheirCutPlaneNodes` sorts the full shell's nodes and requires no two at the same place. Against R2 it fails with "two nodes at (-0.002, 0, 0) m".

### F2: #54's M4 and the charge loops

`surfaceCharges` (`src/solvers/SurfaceCharges.cpp`) loops twice over the boundary triangles:
- the first loop records each fixed triangle's surface and area, and each node's total area;
- the second hands each triangle its area's share of its nodes' reactions.

- **M4a (the first loop starting at triangle 1) is equivalent on any closed surface.** Triangle 0 is then left out of its nodes' total areas as well as being skipped, so its nodes' reactions are shared among the surface's other triangles, and every surface's total is unchanged.
- **M4b (the second loop starting at triangle 1) is #54's M4.** It drops triangle 0's share. It survives here because this mesh's first boundary triangle is on "interface", a `Natural` surface with no charge. On the coaxial section, whose first triangle is on "outer", it fails the charge-balance test (by 4.5e-15 C).

**Correction to #62.** The coaxial section's charge-balance commit (b6ebc16) says #54's M4 survives there because that mesh's first triangle is on the natural end caps. In fact the mutation was applied to the first loop (M4a, equivalent everywhere), and that mesh's first triangle is on "outer". M4b kills that test. The test and its recorded red (M4′) are unchanged. #62's description carries the correction, since the commit message cannot be changed without rewriting pushed history.

## Not run

- The refinement study per mutant, as above.
- The mutants against the other validation and unit tests. This audit asks only whether the two-layer tests have teeth; the solver's own behaviours were audited in #46 to #54.
