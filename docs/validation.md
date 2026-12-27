# Electrostatics: formulation, assumptions and validation {#validation}

This page states what ets's electrostatic solver computes, the assumptions every result rests on,
and the evidence that it computes it correctly (D-144). It gives the equations and their
discretization, the assumptions and limits table, and each validation benchmark with its geometry,
exact solution and literature source, measured errors and convergence rates, and how to reproduce
them. Each check says what it would catch that the others would miss.

The measured numbers and plots are a snapshot of one rigorous CI run, named where they appear,
taken from `docs/validation-data/` and redrawn by `tools/docs/draw_validation_plots.sh`. They are
taken again from the release's CI run at release 0.1 (D-172). The tests themselves live in
`tests/validation/`.

## Formulation

In every volume region, with no free charge (the sources are terminal voltages, D-18), the
potential @f$ \varphi @f$ satisfies

@f[ -\nabla\cdot(\varepsilon_0\varepsilon_r\nabla\varphi) = 0, \qquad
    \mathbf E = -\nabla\varphi, \qquad \mathbf D = \varepsilon_0\varepsilon_r\mathbf E, @f]

with @f$ \varepsilon_r @f$ a symmetric, positive definite tensor per region (D-120, D-122). Each
surface region is either held at a **fixed potential** (`FixedPotential`, a Dirichlet condition;
0 V for a grounded surface) or **natural** (`Natural`): nothing is imposed, which means
@f$ \mathbf D\cdot\mathbf n = 0 @f$ on an outer boundary and no surface charge on an interior one
(D-140).

**Weak form.** For every test function @f$ v @f$ that is zero on the fixed-potential surfaces,

@f[ \int_\Omega \nabla v\cdot(\varepsilon_0\varepsilon_r\nabla\varphi)\,dV = 0 . @f]

The natural condition comes out of it with nothing imposed, and at an interface between materials
the normal component of D is continuous without any special treatment.

**Discretization.** First-order (linear) basis functions on tetrahedra: @f$ \nabla\varphi @f$ is
constant in each element, and the element matrix is
@f$ K_e = V_e\, G_e^{\mathsf T}(\varepsilon_0\varepsilon_r) G_e @f$, with @f$ V_e @f$ the element's
volume and the columns of the 3 × 4 matrix @f$ G_e @f$ the gradients of its four basis functions.
Fixed nodes are moved to the right-hand side and the reduced system is solved by a sparse
LDLᵀ factorization (D-142); the solve is rejected if its normwise backward error exceeds 10⁻¹⁰
(D-144). E and D are reported per element, the potential per node.

**Derived quantities.** The stored energy is @f$ W = \tfrac12\int\mathbf E\cdot\mathbf D\,dV
= \tfrac12\varphi^{\mathsf T}K\varphi @f$. The charge on each fixed surface is the sum of its nodes'
reactions, @f$ r_i = (K\varphi)_i = -\sum_e V_e\nabla\lambda_i\cdot\mathbf D_e @f$, computed from
each element's D; a node on several fixed surfaces shares its reaction among them in proportion to
their area at the node (D-156). The capacitance matrix drives each terminal at 1 V in turn with the others at 0 V and
reads the charges, @f$ Q = CV @f$ (D-141, D-157).

## Assumptions and limits

Every result from the electrostatic solver rests on these (D-144). *Enforced* means the library
throws rather than return a result; *tested* means a test checks the claim; *documented* means only
the documentation protects the user.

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
| Open space is truncated by an air box with grounded or natural outer surfaces. | Too small a box biases capacitance up (grounded) or down (natural). For an isolated conductor natural walls give no answer at all (C = 0): use grounded walls, whose error falls only as a/L. | Tested: the sphere-pair benchmark shows the two bracketing the open-space answer and the gap closing as (s/L)³ for a pair with no net charge, about 2.4 (s/L)³ of C (D-34, D-169). Documented, with guidance on box size. |
| Curved surfaces are approximated by flat triangles. | A geometric error of order h², added to the discretisation error. | Tested: the curved benchmarks include it in the measured convergence rate (D-143). |
| First-order elements: φ, energy and capacitance converge as h², E and D as h, and E is constant per element. | Too coarse a mesh, or a field read from one element near a sharp edge, gives a misleading value. | Tested: refinement studies check the rates (D-143). Documented: users should run their own refinement study, and the page says how. |
| The linear system is solved accurately. | A singular or ill-conditioned matrix could give a quiet wrong answer. | Enforced: a group of volume regions with no fixed potential is rejected (D-140, D-151), a failed factorisation throws `SolverError` (D-149), and the backward error of every solve must be at most 10⁻¹⁰ (D-144). |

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
- **In the rigorous run** (label `rigorous`, D-52, D-74): a refinement study on four meshes, the
  coarse mesh and three levels refined from it by @ref careful-nesting (D-163), each with half the
  element size of the last. This is the accuracy claim: errors must fall at the
  rates the theory of the method guarantees. One mesh can agree with the answer by luck; the rate
  at which the error falls cannot be faked by a compensating error.

## The error measures, and why each

With first-order (linear) tetrahedra and a smooth exact solution, finite element theory (Ciarlet,
*The Finite Element Method for Elliptic Problems*, §3.2 [from memory]) predicts how each kind of error falls with
the mean element size @f$ h @f$. Approximating curved surfaces and interfaces by flat facets keeps
these rates as long as the facets approach the surfaces as @f$ h^2 @f$: Li, Melenk, Wohlmuth and
Zou (ASC Report 13/2008, published in *Appl. Numer. Math.* 60, 2010; Theorems 4.2 and 4.6 of the
report) prove orders 2 and 1 with no logarithmic
factor in 3D, and @ref careful-nesting builds meshes that meet that condition at every level
(D-163, D-164). ets measures four errors, each relative to the size of the quantity it measures:

| Measure | Definition | Expected order | Rigorous criterion |
|---|---|---|---|
| Potential, L² | @f$ \|\varphi_h-\varphi\|_{L^2}/\|\varphi\|_{L^2} @f$ | 2 | 1.9 to 2.1 |
| Field, L² (energy norm) | @f$ \|\mathbf E_h-\mathbf E\|_{L^2}/\|\mathbf E\|_{L^2} @f$ | 1 | 0.95 to 1.05 |
| Capacitance | @f$ |Q_h/V - C|/C @f$ | 2 | 1.9 to 2.1 |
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
  factor @f$ |\log h| @f$, assumes a quasi-uniform family of meshes. Careful nesting gives one,
  but the maximum is set by a few nodes near the coarse mesh's worst elements, and its measured
  orders are still rising on the finest meshes (0.97, 1.33 and 1.55 on the concentric spheres).
  So the study requires the error to fall at every refinement and reports the rate without a
  threshold, until the open question in `PROJECT.md` on a nodal threshold is settled.

The rate criteria are D-164's. For each of the first three measures, the observed order between
two meshes is @f$ p = \ln(e_c/e_f)/\ln(h_c/h_f) @f$, and:

- the finest pair's order is within 5% of theory, on both sides;
- no order dips by more than 0.03 from one pair of meshes to the next;
- every error, the nodal maximum included, falls at every refinement.

**Why 5%, and why on both sides.** The theoretical orders are exact limits, so the margin only
has to absorb the higher-order terms still present on the finest pair. On careful-nesting meshes
those are small: across six different coarse meshes of the two-layer spheres, the finest-pair
orders were within 1.9% of theory. 5% leaves room for other benchmarks and builds while still
rejecting a defect that lowers an order, such as an O(h) geometry error, which gives about 1
instead of 2. An order *above* theory is as suspect as one below: errors of opposite sign that
cancel can raise an observed order, and a planted interface defect gave a capacitance order of
5.65. Slice 5b's earlier 10% margin had no source; its figure resembles the safety-factor rule of
Roy and Oberkampf's Grid Convergence Index [from memory], which estimates one solution's uncertainty and is not
a pass mark for code (D-164).

**Why the orders must be smooth.** On careful nesting the orders rise steadily towards theory as
the higher-order terms die away: 1.91, 1.94 and 1.97 for the concentric spheres' potential. A
defect shows as orders that fall from pair to pair, even where the finest pair alone would look
acceptable: an interface defect planted during slice 5c's investigation gave potential orders of
1.79, 1.73 and 1.56. The largest dip measured on a correct solver was 0.018, so 0.03 allows for
rounding and small irregularities in the coarse mesh while catching a falling sequence.

**Why the finest pair is held to the band.** The coarsest mesh puts only two or three elements
across the gap, so its error is not yet in the asymptotic regime, where the order becomes a
constant (Oberkampf and Trucano, *Design of and comparison with verification and validation
benchmarks*). The finest pair is the best estimate of that constant; the coarser pairs are held to
the smoothness rule and to falling errors.

**Why careful nesting, not independent meshes.** Slice 5b first meshed each level independently
with Gmsh. Each such mesh is a different arrangement of elements, so the observed order depends on
how the arrangements happen to differ: the same problem meshed by a second script gave
finest-pair orders of 1.84, 0.92 and 1.76 instead of 2.03, 2.0 and 2.0, at the same finest
errors. Careful nesting keeps every node, splits each element the same way and puts new surface
nodes on the exact surface, so successive meshes differ only in size. @ref careful-nesting
explains the method and compares it with independent meshes and with Gmsh's own refinement.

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

### Concentric spheres {#validation-concentric-spheres}

*Slice 5b.* A dielectric between a sphere held at V and an outer sphere
at 0 V, with the exact potential @f$ \varphi = V(1/r - 1/r_2)/(1/r_1 - 1/r_2) @f$ and capacitance
@f$ C = 4\pi\varepsilon_0\varepsilon_r r_1 r_2/(r_2 - r_1) @f$. This is the simplest problem with
a curved geometry and a non-uniform field: the field falls as @f$ 1/r^2 @f$ across the gap.
Errors in the element integrals, the boundary conditions, the geometry reading and the field and
charge post-processing all show. The values @f$ \varepsilon_r = 4 @f$ and V = 2.5 V are
deliberately not 1, so that a lost factor of either shows in the results. Its study refines the
coarse mesh (438 nodes, largest edge 0.5 mm) three times by careful nesting, to 142 566 nodes;
the finest solve takes about 14 minutes in the Debug build. The whole shell is solved, so no
symmetry reduction is needed (D-165). Measured orders, coarsest pair first: potential 1.91, 1.94,
1.97; field 0.97, 0.99, 0.99; capacitance 1.96, 1.96, 1.98; nodal potential 0.97, 1.33, 1.55
(reported only). The finest errors are 0.099% (potential), 3.4% (field), 0.051% (capacitance)
and 0.27% of V (nodal).

@image html concentric-spheres.svg "The concentric spheres, in cross-section."

Measured relative errors per careful-nesting level (snapshot of rigorous run [51959323863](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/runs/51959323863) on `main` at 3ad9229, Debug build; `docs/validation-data/`):

| Level | h (µm) | Potential | Field | Capacitance | Nodal (of V) |
|---|---|---|---|---|---|
| 0 | 265.8 | 5.565e-02 | 2.657e-01 | 3.015e-02 | 3.957e-02 |
| 1 | 133.4 | 1.486e-02 | 1.358e-01 | 7.812e-03 | 2.021e-02 |
| 2 | 66.7 | 3.875e-03 | 6.859e-02 | 2.010e-03 | 8.055e-03 |
| 3 | 33.4 | 9.901e-04 | 3.445e-02 | 5.109e-04 | 2.749e-03 |
| order 0→1 | | 1.914 | 0.973 | 1.958 | 0.974 |
| order 1→2 | | 1.942 | 0.987 | 1.961 | 1.329 |
| order 2→3 | | 1.969 | 0.994 | 1.977 | 1.552 |

@image html concentric-spheres-convergence.svg "Relative errors against the mean element size, with order-2 and order-1 reference lines."

### Two-layer spheres {#validation-two-layer-spheres}

*Slice 5c.* The same geometry with two dielectrics in series. This adds an
internal interface where @f$ \varepsilon_r @f$ jumps: the normal component of D must be
continuous and E must jump by the ratio of permittivities. Tissue models are mostly made of such
layers, so this is the case that matters most for the project. The spheres have radii 1 mm and
2 mm with the interface at 1.5 mm, @f$ \varepsilon_{r} = 2 @f$ inside it and 8 outside, so E
jumps by a factor of 4; the exact capacitance is that of two spherical capacitors in series,
@f$ C = 4\pi\varepsilon_0 / [(1/r_1 - 1/r_m)/\varepsilon_1 + (1/r_m - 1/r_2)/\varepsilon_2] @f$.
The interface is a surface of the mesh, so careful nesting keeps it on the exact sphere at every
level, as the interface theory requires (Li, Melenk, Wohlmuth and Zou, 2010). It is solved on
one octant, with natural conditions on the three cut planes, a reduction proven as D-165 asks:
- *the argument*: the geometry, materials and boundary values are unchanged by the reflections
  @f$ x \to -x @f$, @f$ y \to -y @f$, @f$ z \to -z @f$, and the solution is unique, so it has
  the same symmetry; its derivative normal to each cut plane is therefore zero, which is the
  natural condition, and the octant's solution is the full one restricted to it. The same
  argument holds for the discrete problem on a mesh that is its own mirror image;
- *the rescaling*: the octant holds an eighth of the charge and the energy, so its charge is
  compared with @f$ CV/8 @f$; relative errors of the potential and field need none;
- *the check*: a per-PR test reflects the coarse octant across the three planes into the full
  shell (`reflectAcrossPlane`, a test helper), solves both, and requires the octant's nodal
  potentials and eight times its charge and energy to match the full shell's to the solver's
  tolerance of 1e-10. They match to about 1e-15, rounding; a mirror stretched by 1% fails it.

The coarse octant (largest edge 0.25 mm, half of each layer's thickness) has 456 nodes. Its
study refines it three times, to 150 417 nodes, whose solve takes about 14 minutes in the Debug
build; the full shell to that level would be eight times larger. Measured orders, coarsest pair
first: potential 1.91, 1.94, 1.97; field 0.98, 0.99, 1.00; capacitance 1.94, 1.96, 1.99; nodal
potential 1.43, 1.55, 1.66 (reported only). The finest errors are 0.046% (potential), 2.0%
(field), 0.020% (capacitance) and 0.14% of V (nodal). Fitting the interface matters: with it
left out of the projections, its new nodes stay on the coarse mesh's flat facets, and the study
fails every check, the potential and field errors growing at the last refinement (orders
−0.22 and −0.33).

The exact field is evaluated by radius. Between an element's flat face and the curved interface
lies a sliver, O(h²) thick, where the computed field belongs to one layer and the exact field to
the other. It adds a term of order h to the field's L² error, the same order as the
discretization error, so it changes the field error's size slightly and its order not at all.

@image html two-layer-spheres.svg "The two-layer spheres: the solved octant, cut at z = 0."

Measured relative errors per careful-nesting level (snapshot of rigorous run [51959323863](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/runs/51959323863) on `main` at 3ad9229, Debug build; `docs/validation-data/`):

| Level | h (µm) | Potential | Field | Capacitance | Nodal (of V) |
|---|---|---|---|---|---|
| 0 | 130.7 | 2.593e-02 | 1.557e-01 | 1.180e-02 | 3.480e-02 |
| 1 | 65.4 | 6.908e-03 | 7.914e-02 | 3.087e-03 | 1.292e-02 |
| 2 | 32.7 | 1.808e-03 | 3.992e-02 | 7.943e-04 | 4.412e-03 |
| 3 | 16.4 | 4.625e-04 | 2.001e-02 | 2.000e-04 | 1.398e-03 |
| order 0→1 | | 1.911 | 0.978 | 1.937 | 1.431 |
| order 1→2 | | 1.935 | 0.988 | 1.959 | 1.551 |
| order 2→3 | | 1.967 | 0.997 | 1.990 | 1.658 |

@image html two-layer-spheres-convergence.svg "Relative errors against the mean element size, with order-2 and order-1 reference lines."

### Coaxial cylinders {#validation-coaxial-cylinders}

*Slice 5c.* A second curved geometry, with a logarithmic potential instead
of a @f$ 1/r @f$ one. It covers a field that is uniform along an axis and needs natural (zero-flux)
ends to be exact, which tests the `Natural` condition (D-63) on a curved problem. The cylinders
have radii 1 mm (at 2.5 V) and 2 mm (at 0 V) and are cut to 2 mm long, with
@f$ \varepsilon_r = 3 @f$; the exact potential is @f$ \varphi = V\ln(b/\rho)/\ln(b/a) @f$ and the
capacitance @f$ C = 2\pi\varepsilon_0\varepsilon_r L/\ln(b/a) @f$. The field is radial, so
@f$ \mathbf D\cdot\mathbf n = 0 @f$ on the end caps: the natural condition holds there
exactly, and the section has the infinite cylinders' solution with no fringing. The rims, where
a cylinder meets a cap at a right angle, are no singularity, since the exact solution is smooth
up to them. Careful nesting projects the two cylinders; the caps are flat, and a cylinder's
projection keeps a rim node on its cap. The coarse mesh (largest edge 0.5 mm) has 330 nodes;
the study refines it three times, to 95 712 nodes, whose solve takes about 2.5 minutes in the
Debug build, so the whole section is solved. Measured orders, coarsest pair first: potential
1.95, 1.97, 1.99; field 0.99, 1.00, 1.00; capacitance 1.98, 1.99, 2.00; nodal potential 1.47,
1.62, 1.72 (reported only). The finest errors are 0.048% (potential), 2.0% (field), 0.017%
(capacitance) and 0.13% of V (nodal). With the cylinders left out of the projections the study
fails every check, the potential's error growing at the last two refinements.

@image html coaxial-cylinders.svg "The coaxial section, cut through its axis."

Measured relative errors per careful-nesting level (snapshot of rigorous run [51959323863](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/runs/51959323863) on `main` at 3ad9229, Debug build; `docs/validation-data/`):

| Level | h (µm) | Potential | Field | Capacitance | Nodal (of V) |
|---|---|---|---|---|---|
| 0 | 265.2 | 2.925e-02 | 1.600e-01 | 1.084e-02 | 3.624e-02 |
| 1 | 132.6 | 7.554e-03 | 8.056e-02 | 2.751e-03 | 1.306e-02 |
| 2 | 66.3 | 1.922e-03 | 4.037e-02 | 6.920e-04 | 4.250e-03 |
| 3 | 33.2 | 4.845e-04 | 2.019e-02 | 1.730e-04 | 1.287e-03 |
| order 0→1 | | 1.953 | 0.990 | 1.979 | 1.473 |
| order 1→2 | | 1.974 | 0.997 | 1.991 | 1.620 |
| order 2→3 | | 1.989 | 1.000 | 2.000 | 1.723 |

@image html coaxial-cylinders-convergence.svg "Relative errors against the mean element size, with order-2 and order-1 reference lines."

### A pair of spheres in an air box {#validation-sphere-pair}

*Slice 5d, D-169.* Two equal conducting spheres, radius
1 mm with centres 4 mm apart, held at +V/2 and −V/2 in a cubic box that stands in for open space
(D-34). It tests the one assumption the other benchmarks can't: that a finite box with grounded
or natural outer walls approximates open space, and how well. Its exact open-space capacitance,
@f$ C = 4\pi\varepsilon_0 (C_{aa} - C_{ab})/2 @f$, comes from the two-sphere capacitance
coefficients (Lekner, *Proc. R. Soc. A* 468, 2012, eqs 1.4 and 1.5 [partly read: the first six PDF pages, which hold them]; Maxwell and Smythe [secondary, via Lekner]), and agrees
to 2e-13 with two independent calculations.
- *The bracket.* With the spheres' potentials fixed, the field minimizes the stored energy
  (Dirichlet's principle; Jackson, *Classical Electrodynamics*, 3rd ed., §1.12), and
  @f$ C = 2W/V^2 @f$. A grounded box's solution, extended by zero outside it, is admissible in
  open space, so its capacitance is at least C; the open-space solution, restricted to the box,
  is admissible for a box with natural walls, whose condition @f$ \mathbf D\cdot\mathbf n = 0 @f$
  is what the minimum satisfies there, so that box's capacitance is at most C. This is why a
  pair is used rather than one sphere: an isolated conductor with natural walls has nowhere to
  send its field, and its capacitance is zero at every box size.
- *The closing law.* The pair carries no net charge, so its far field is a dipole's, falling as
  @f$ r^{-3} @f$; the energy outside a box of side L, and with it the bracket's width, falls as
  @f$ (s/L)^3 @f$, s the spacing. Measured, the gap is about @f$ 2.4\,(s/L)^3 @f$ of C: a box six
  times the spacing brackets C within 1%, thirteen times within 0.1%. For a net charge, whose
  field falls only as @f$ r^{-2} @f$, a grounded box's error falls only as a/L.
- *The octant.* By symmetry one eighth is solved: the planes through the spheres' axis are
  natural (each sphere is its own mirror image there) and the mid-plane is held at 0 V (each
  sphere's mirror is the other, at the opposite voltage, so the potential is odd across it). A
  per-PR test reflects the octant into the full pair, the mirror sphere renamed and held at
  −V/2, and requires the two solutions to agree to the solver's tolerance (D-165); they agree to
  about 1e-15.
- *The checks.* Per PR, on the box four times the spacing: each wall's coarse capacitance within
  its measured value plus 10%, grounded strictly above natural on the same mesh (exact for the
  discrete solutions too, the grounded problem being the natural one with more constraints), the
  charge balance and @f$ W = \tfrac12\sum Q_iV_i @f$, and the octant's equivalence. The study,
  at boxes 3, 4, 6 and 8 times the spacing with three careful-nesting levels each, checks D-169's
  three criteria, since the truncation error doesn't fall with h and D-164's orders against an
  exact answer can't apply:
  1. at each box size, the order observed from three nested levels (without an exact answer
     for the box: @f$ p = \ln((C_0-C_1)/(C_1-C_2))/\ln 2 @f$) is within D-164's band, 1.9 to 2.1
     (measured 2.01 to 2.04);
  2. the capacitances extrapolated to h = 0 bracket C, grounded above and natural below, each
     margin at least ten times the extrapolation's uncertainty, the shift when the observed
     order replaces 2 (measured: at least 55 times);
  3. the bracket's width closes with an exponent within 5% of 3 between successive box sizes
     (measured 2.99, 2.99, 3.00).

  Each criterion fails against a defect it is meant to catch: a sphere left on the coarse
  mesh's flat facets fails the bracket, an unrefined level fails the order, and a box of the
  wrong size fails the closing law. The study's finest solves take a few minutes in the Debug
  build.

@image html sphere-pair.svg "The sphere pair: the z = 0 plane, the solved octant shaded."

Capacitances per careful-nesting level, observed orders and extrapolated errors against the open-space value, per box size and kind of wall (snapshot of rigorous run [51959323863](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/runs/51959323863) on `main` at 3ad9229, Debug build; `docs/validation-data/`):

| Box / spacing | Walls | C, level 0 (F) | C, level 1 (F) | C, level 2 (F) | Order | Extrapolated error |
|---|---|---|---|---|---|---|
| 3 | grounded | 7.98603e-14 | 7.78282e-14 | 7.73334e-14 | 2.038 | +3.434% |
| 3 | natural | 7.29381e-14 | 7.12485e-14 | 7.08351e-14 | 2.031 | -5.240% |
| 4 | grounded | 7.81864e-14 | 7.62603e-14 | 7.57880e-14 | 2.028 | +1.373% |
| 4 | natural | 7.52447e-14 | 7.34734e-14 | 7.30376e-14 | 2.023 | -2.298% |
| 6 | grounded | 7.75816e-14 | 7.55635e-14 | 7.50662e-14 | 2.021 | +0.394% |
| 6 | natural | 7.67035e-14 | 7.47342e-14 | 7.42483e-14 | 2.019 | -0.697% |
| 8 | grounded | 7.74054e-14 | 7.53921e-14 | 7.48938e-14 | 2.014 | +0.162% |
| 8 | natural | 7.70345e-14 | 7.50418e-14 | 7.45484e-14 | 2.014 | -0.298% |

@image html sphere-pair-convergence.svg "Extrapolated relative errors and the gap between the walls against the box size, with an order −3 reference line."

### Anisotropic media: no benchmark, by design {#validation-anisotropic}

*Slice 5e, D-171.* Anisotropic concentric
ellipsoids were planned (D-158) and not built, because they would catch nothing the unit tests
miss. The patch tests in `ElectrostaticSolverTest` use rotated, full permittivity tensors,
including two different ones in a layered stack, and reproduce linear and piecewise-linear
potentials exactly, which checks every entry of the tensor in the element stiffness and the
displacement. Defects in the tensor path run as mutations (off-diagonal terms ignored, their
signs flipped, two entries swapped) each fail those tests, and pass every benchmark on this page.
Convergence then follows from a change of variables: with @f$ F F^{\mathsf T} = \varepsilon_r @f$,
a uniform anisotropic problem on a mesh is exactly the isotropic problem on the mesh mapped by
@f$ F^{-1} @f$, its element stiffness @f$ \det F @f$ times the isotropic one, so the rates the
isotropic benchmarks show carry over. Slice 5e's probe confirmed both: the mapping identity to
8e-16, and finest orders 1.96, 1.011 and 1.988 (potential, field, capacitance) on an ellipsoid
shell with eigenvalues 1, 3 and 10. The argument fails once the tensor varies in space (fibre
orientations, D-122) or elements are of higher order; an anisotropic benchmark comes with
either.

## Diagrams and plots

Each benchmark has a geometry diagram (`docs/images/<benchmark>.svg`, drawn by hand) and a
convergence plot (`docs/images/<benchmark>-convergence.svg`, drawn from the snapshot tables by
`tools/docs/loglog_plot.py`, a standard-library script with its own tests). The diagrams show
what each test is; the plots show the same numbers as the tables. Neither decides anything: the
quantitative checks above pass or fail. Renderings of each benchmark's solution with ParaView,
planned in D-160, were deferred: they could only be checked for being non-empty, so they would
catch no defect, and a geometry diagram explains a benchmark more directly (D-172).

## Reproducing these results

From the repository root, with Gmsh 4.15.2 installed (D-159):

```sh
cmake --preset clang -DETS_RIGOROUS_TESTS=ON && cmake --build --preset clang
ctest --preset clang -L validation                 # the per-PR checks, seconds
ctest --preset clang -L rigorous --verbose -j3     # the refinement studies, about 20 minutes
```

The studies print the tables on this page. To update the snapshot, copy each study's table from a
rigorous run on `main` into `docs/validation-data/` with the run and commit in its header, redraw
the plots with `tools/docs/draw_validation_plots.sh`, and update the tables and the run named on
this page. The meshes are deterministic (Gmsh is pinned and single-threaded, D-159), so another
machine reproduces the errors to rounding; solve times differ.

## What is not checked here

- **Element order above one.** Only first-order tetrahedra exist (v1).
- **Iterative solvers.** The direct solver's accuracy is fixed by its backward-error check
  (D-144); iterative solvers, when they come, will need their own stopping-criterion checks.
- **Physical correctness of tissue properties.** That belongs to the reference data
  (`docs/reference/`) and to validation against measurements in later milestones.
