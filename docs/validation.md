# Validation {#validation}

This page explains how ets shows that its solutions are right, and why each check is there.
Milestone 3's validation benchmarks (D-143, D-144, D-158) compare the electrostatic solver with
problems whose answers are known exactly. Each check below says what it would catch that the
others would miss. The numbers come from the tests themselves (`tests/validation/`).

## Two kinds of evidence

**Verification** asks whether the code solves its equations correctly. **Validation** asks
whether those equations describe the physics. ets's benchmarks are mostly verification: each has
a closed-form solution of the same equation the solver discretizes,
@f$ -\nabla\cdot(\varepsilon_0\varepsilon_r\nabla\varphi) = 0 @f$, so any disagreement beyond the
discretization error is a defect in the code. Validation against measured tissue data comes later
(milestones 5 and 9).

A benchmark has two halves, run at different times:

- **On every PR** (CTest label `validation`): the benchmark on one coarse mesh, with each error
  bounded by its measured value plus 10%. Gmsh is pinned and meshes on one thread (D-159), so the
  coarse mesh is the same on every run and its errors are reproducible to rounding. A change that
  makes the discretization worse fails within minutes. These bounds are regression checks, not
  accuracy claims: the coarse meshes are deliberately cheap and their errors are a few per cent.
- **In the rigorous run** (label `rigorous`, D-52, D-74): a refinement study on four meshes, each
  with half the element size of the last. This is the accuracy claim: errors must fall at the
  rates the theory of the method guarantees. One mesh can agree with the answer by luck; the rate
  at which the error falls cannot be faked by a compensating error.

## The error measures, and why each

With first-order (linear) tetrahedra and a smooth exact solution, finite element theory (Ciarlet,
*The Finite Element Method for Elliptic Problems*, §3.2) predicts how each kind of error falls with
the mean element size @f$ h @f$. Approximating curved surfaces by flat facets adds an error of the
same order (Strang and Berger, 1971), so the rates still hold on curved geometry. ets measures four
errors, each relative to the size of the quantity it measures:

| Measure | Definition | Expected order | Rigorous criterion |
|---|---|---|---|
| Potential, L² | @f$ \|\varphi_h-\varphi\|_{L^2}/\|\varphi\|_{L^2} @f$ | 2 | ≥ 1.8 |
| Field, L² (energy norm) | @f$ \|\mathbf E_h-\mathbf E\|_{L^2}/\|\mathbf E\|_{L^2} @f$ | 1 | ≥ 0.9 |
| Capacitance | @f$ |Q_h/V - C|/C @f$ | 2 | ≥ 1.8 |
| Nodal potential | @f$ \max_i|\varphi_i-\varphi(\mathbf x_i)|/V @f$ | 2 (up to a log factor) | must fall; rate reported |

- **Potential in L²** is the standard global accuracy measure for the method. It catches errors
  in the assembled equations, the boundary values and the geometry anywhere in the domain. A
  single-point check could miss these if they happen to cancel there.
- **Field in L²** is what most applications use: E and D drive forces, currents and heating. It
  converges one order slower than the potential, because differentiating a piecewise-linear
  function loses an order. Testing it separately catches errors in the gradient, its sign and the
  field post-processing, which the potential cannot see. For example, a field with the wrong sign
  leaves the potential exactly right.
- **Capacitance** is the quantity engineers read off a model, and it tests a different code path:
  surface charges come from the nodal reactions (D-156), not from the field. It converges at twice
  the field's rate because the energy is quadratic in the field error (Galerkin orthogonality).
  It catches a lost @f$ \varepsilon_0 @f$ or @f$ \varepsilon_r @f$, which leaves the potential of
  a uniform dielectric unchanged, and errors in the charge sharing.
- **Nodal potential** is the worst case at any single node, where the averaged L² measure could
  hide a local defect such as one wrongly placed boundary node. Its theoretical order, 2 up to a
  factor @f$ |\log h| @f$, assumes a quasi-uniform family of meshes. Independent Gmsh meshes don't
  guarantee that, so the study requires the error to fall at every refinement, and reports the
  rate without a threshold.

**Being replaced (D-163, D-164).** The criteria in the table above, and the independent meshes
described below, are those of slice 5b. Slice 5c's investigation showed that independent meshes
make the observed order depend on the mesh family, and that the 10% margin had no source. Each
study is moving to meshes made by @ref careful-nesting, with D-164's criteria: the finest pair's
orders within 5% of theory on both sides (1.9–2.1 for the potential and capacitance, 0.95–1.05
for the field), orders that do not dip by more than 0.03 from one pair to the next, and every
error falling at every refinement. This page is updated as each study moves.

**Why the rate thresholds are 10% below theory.** An observed order from two meshes is only an
estimate: unstructured meshes are not exact refinements of each other, and higher-order terms
remain. A margin of 10% rejects a defect that lowers the order, such as an O(h) boundary error,
which would give about 1 instead of 2. It tolerates the scatter of independent meshes.

**Why only the finest pair of meshes is held to the rate.** On the coarsest meshes only two or
three elements cross the benchmark's gap, so the error is not yet in its asymptotic regime. The
measured orders there are 1.2 and 1.8 for the potential, against 2.0 on the finest pair. The finest pair
is the best estimate of the asymptotic order, and every refinement is still required to lower
every error.

**Mean element size.** The rates use @f$ h = (|\Omega_h|/N)^{1/3} @f$: the edge of a cube with a
tetrahedron's mean volume. On an unstructured mesh the largest edge says little about the rest,
and the mean size halves exactly when every element is split into eight.

**Quadrature.** Errors are integrated with the degree-5 Grundmann–Möller rule (15 points per
tetrahedron), which is exact for every polynomial of degree at most 5. That was checked in exact
rational arithmetic for every monomial when the rule was written, and the test-support tests check
it on degree-4 integrands over irregular meshes. Its own error falls two orders faster than the
errors it measures, so it does not distort the rates.

## Identities that hold exactly

Two checks have no discretization error at all, so they are held to the solver's residual, not to
an accuracy bound:

- **Charge balance**, @f$ Q_\text{inner} + Q_\text{outer} = 0 @f$: the stiffness matrix's rows sum
  to zero, so the reactions sum to minus the free rows' residual. This catches charges lost or
  counted twice, such as a skipped triangle, which an accuracy bound of a few per cent would miss.
- **Energy and charge**, @f$ W = \tfrac12 \sum_i Q_i V_i @f$ (D-141): the energy from the fields
  and the energy from the charges are computed by different code paths and must agree. This
  catches a wrong factor in either.

Both hold to within the solver's backward error of 1e-10 (D-144). The measured values are below
1e-12.

## The benchmarks, and why each

Each benchmark adds something the others can't test.

- **Concentric spheres** (slice 5b). A dielectric between a sphere held at V and an outer sphere
  at 0 V, with the exact potential @f$ \varphi = V(1/r - 1/r_2)/(1/r_1 - 1/r_2) @f$ and capacitance
  @f$ C = 4\pi\varepsilon_0\varepsilon_r r_1 r_2/(r_2 - r_1) @f$. This is the simplest problem with
  a curved geometry and a non-uniform field: the field falls as @f$ 1/r^2 @f$ across the gap.
  Errors in the element integrals, the boundary conditions, the geometry reading and the field and
  charge post-processing all show. The values @f$ \varepsilon_r = 4 @f$ and V = 2.5 V are
  deliberately not 1, so that a lost factor of either shows in the results.
- **Two-layer spheres** (slice 5c). The same geometry with two dielectrics in series. This adds an
  internal interface where @f$ \varepsilon_r @f$ jumps: the normal component of D must be
  continuous and E must jump by the ratio of permittivities. Tissue models are mostly made of such
  layers, so this is the case that matters most for the project.
- **Coaxial cylinders** (slice 5c). A second curved geometry, with a logarithmic potential instead
  of a @f$ 1/r @f$ one. It covers a field that is uniform along an axis and needs natural (zero-flux)
  ends to be exact, which tests the `Natural` condition (D-63) on a curved problem.
- **Sphere in an air box** (slice 5d). A dielectric sphere in a uniform applied field, with an
  outer box standing in for infinite space (D-34). The exact solution is for an unbounded domain,
  so this measures the error from truncating space at a finite box. That error doesn't fall with h,
  and the study must show it stays below a stated bound.
- **Anisotropic concentric ellipsoids** (slice 5e, D-158). The concentric spheres stretched by an
  anisotropic, rotated @f$ \varepsilon_r @f$. The change of variables
  @f$ \mathbf y = \varepsilon_r^{-1/2}\mathbf x @f$ turns the problem into Laplace's equation, so
  the exact solution is known and @f$ C = \sqrt{\det\varepsilon_r}\,4\pi\varepsilon_0 r_1 r_2/(r_2 -
  r_1) @f$. This is the only benchmark that checks the full tensor path, off-diagonal terms
  included, on curved geometry. It replaced a manufactured solution, which would have needed a
  volume source term that nothing else uses (D-158).

## Pictures

The rigorous run will also render each benchmark's solution with ParaView, for this page and for
review (D-160): for example, the potential on a cut through the spherical shell, and the pointwise
error for the ellipsoids. They are compared with nothing. The quantitative checks above decide
pass or fail, because a picture can't show that a value is right to 1e-3. Pixel-compared reference
images would also fail at every Gmsh update, for no physical reason.

## What is not checked here

- **Element order above one.** Only first-order tetrahedra exist (v1).
- **Iterative solvers.** The direct solver's accuracy is fixed by its backward-error check
  (D-144); iterative solvers, when they come, will need their own stopping-criterion checks.
- **Physical correctness of tissue properties.** That belongs to the reference data
  (`docs/reference/`) and to validation against measurements in later milestones.
