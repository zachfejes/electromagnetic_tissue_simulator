# Numerical and Scientific Code Testing Reference

Read this when the project does numerical or scientific computation: a linear-algebra dependency such as Eigen in its build files, or a `PROJECT.md` that describes physics, simulation or numerical methods. It applies in addition to the general guidance in `../SKILL.md` and the language references.

## Tolerances

- Every floating-point comparison uses a named tolerance constant with a comment saying where its size comes from (rounding error, discretization error, solver stopping criterion):

  ```cpp
  // Direct solve on a 10-element mesh: error is rounding only.
  constexpr double SOLVE_RELATIVE_TOLERANCE = 1e-12;
  ```

- Use **relative** tolerance for quantities with a natural scale (fields, impedances, energies), and **absolute** tolerance for values expected to be zero or near zero.
- Make tolerances as tight as the method allows. A tolerance loosened until the test passes hides bugs; if a tolerance must grow, explain why in the PR.
- Compare complex values on both the real and imaginary parts, or on magnitude and phase, whichever the requirement is stated in.

## Analytical Reference Solutions

- Validation tests compare against a closed-form solution (an infinite wire, a charged sphere, skin depth in a half-space). Write that solution in the test code, independently of the production code, with the formula and its source in a comment.
- An analytical reference function is not a "computed expected value" in the sense of the Warning Signs in `../SKILL.md`, as long as it shares no code with the implementation. It must not call production functions, and production code must not call it.
- Unit tests of small formulas use hand-computed spot values written out as literals, with the calculation shown in a comment.

## Convergence Tests

- A single comparison at one mesh size can pass by luck. Accuracy tests also check that the error falls at the expected rate as the mesh is refined:
  - Measure the error on at least three successively refined meshes.
  - Compute the observed order from consecutive pairs: `log(error_coarse / error_fine) / log(h_coarse / h_fine)`.
  - Assert the observed order is at least the theoretical order minus a stated margin (for example, at least 1.8 for a method expected to converge at order 2).
- Fast (per-PR) runs use coarse meshes; full refinement studies run in the slower, rigorous suite.

## Invariants Worth Testing

- Symmetry and definiteness of matrices that the method guarantees to be symmetric or positive definite.
- Conservation: net current into a conductor equals net current out; total charge is preserved.
- Reciprocity and superposition: swapping source and observer, or adding sources, gives the result the physics predicts.
- Invariance under rigid motion: translating or rotating the whole model leaves scalar results unchanged.
- Units and scaling: doubling a source doubles a linear response; changing units of the input consistently changes the output consistently.

## Determinism

- Results must not depend on test order, thread count or run. Fix random seeds. If parallel reductions change the order of floating-point additions, use a tolerance that covers it and say so in the tolerance comment.

## Mutation Check Examples

Realistic mutations for numerical code, which at least one test should catch:

- A sign error, or a missing factor of 2, π or 4π.
- Swapped physical constants (μ₀ for ε₀), or a wrong unit prefix (mm for m).
- Wrong local node or edge ordering in an element, or a wrong edge orientation.
- A boundary condition applied to the wrong surface, or not applied at all.
- An off-by-one in a quadrature loop, or the wrong quadrature weights.
