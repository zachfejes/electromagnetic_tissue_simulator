# Careful nesting {#careful-nesting}

This page describes how ets makes the meshes for its refinement studies, and why. **Careful
nesting** refines one coarse mesh uniformly: it keeps every node, splits every element into
similar children by a fixed rule, and places every new boundary node on the exact surface. It is
the rule for every refinement study in ets's tests and benchmarks (D-163), and the recommended
practice for a user's own convergence study (see [The rule](#careful-nesting-rule)). The
acceptance criteria it makes possible are D-164's; @ref validation explains the error measures.

## What a refinement study needs

A refinement study measures how fast each error falls as the element size @f$ h @f$ halves, and
compares that observed order with the order the theory guarantees. For first-order tetrahedra and
a solution that is smooth in each material, the theory guarantees order 2 for the potential in
@f$ L^2 @f$ and order 1 in the energy norm (the field in @f$ L^2 @f$); the capacitance comes from
the stored energy and falls as the square of the energy-norm error, so at order 2.

Those orders are proved for a *family* of meshes with two properties, and the observed order is
only meaningful if the study's meshes have both:

1. **The boundaries and interfaces are resolved to second order.** Li, Melenk, Wohlmuth and Zou
   (2010) bound the errors by the mesh's mismatch @f$ \delta @f$ with the exact interface:
   @f[ \|u-u_h\|_{H^1} \lesssim \sqrt{\delta} + h, \qquad \|u-u_h\|_{L^2} \lesssim h^2 + \delta @f]
   (their Theorems 4.2 and 4.6, for first-order elements). A mesh whose boundary and interface
   nodes lie on the exact surfaces has @f$ \delta = O(h^2) @f$ (their Example 3.2), which gives
   the optimal orders 2 and 1, with no logarithmic factor (their Remark 4.9). A mismatch of
   @f$ \delta = O(h) @f$, such as nodes placed on the coarse mesh's flat facets, gives only 1 and
   ½. Chen and Zou (1998) prove the same rates for fitted meshes in 2D up to factors of
   @f$ |\log h| @f$ (their Theorem 2.2), which come from a two-dimensional Sobolev embedding (their
   Lemma 2.1); Xu and Zhang cite Bramble and King (1996) for the interpolation estimate without
   the logarithm.
2. **The family is quasi-uniform with bounded shape.** The constants in those bounds depend on the
   elements' shape. If the shapes change from one mesh to the next, the constants change too, and
   the ratio of two errors measures the change of constant as much as the order.

Oberkampf and Trucano, *Design of and comparison with verification and validation benchmarks*,
ask that the observed order "matches (or nearly matches)" the formal order in the asymptotic
region, where the observed order "becomes a constant", on at least three meshes. Property 2 is
what lets the observed order become a constant.

## Three ways to make the finer meshes

| | Independent meshes | Gmsh's `RefineMesh` | Careful nesting |
|---|---|---|---|
| Finer mesh | Meshed again from the geometry with half the size | Each element split by Gmsh | Each element split by `ets::test::refineNested` |
| Coarse nodes kept | No | Yes | Yes |
| New boundary nodes on the exact surface | Yes | Yes (projected onto the CAD surface) | Yes (projected by an analytic projection) |
| Element shapes from level to level | Different every time | Degrade at every split | Similar children, quality kept |

**Independent meshes** have exact boundaries, but every mesh is a different arrangement of
elements, so the constants of property 2 change randomly between levels. The observed order then
depends on the mesh family as well as on the code. In slice 5c's investigation, the concentric
spheres of slice 5b meshed by a second script reached the same finest errors (0.210% potential,
4.59% field, 0.130% capacitance) as 5b's own meshes, but finest-pair orders of 1.84, 0.92 and
1.76 instead of 2.03, 2.0 and 2.0: a capacitance criterion of 1.8 would have failed correct code.

**Gmsh's `RefineMesh`** keeps every node and moves new boundary nodes onto the CAD surface, so
property 1 holds. Its split rule lowers the element quality at each level, as much away from the
curved surfaces as on them, so the cause is the split, not the projection: after three levels the
worst radius ratio (@f$ 3 r_\text{in}/R_\text{circ} @f$, 1 for a regular tetrahedron) was 0.04
and 6% of the elements were below 0.3. Property 2 fails, and the orders approach theory slowly.

**Careful nesting** keeps both properties. Measured in slice 5c's investigation (Release builds,
four levels each, the finest pair's orders for the potential, field and capacitance):

| Problem | Independent meshes | Gmsh `RefineMesh` | Careful nesting | Theory |
|---|---|---|---|---|
| Two-layer spheres, octant (εᵣ 2 inside, 8 outside) | not measured | 1.82, 0.93, 1.84 | 1.97, 0.99, 1.97 | 2, 1, 2 |
| Coaxial section (εᵣ 3, natural ends) | not measured | 1.76, 0.93, 1.80 | 1.99, 1.00, 2.00 | 2, 1, 2 |

On the coax, careful nesting also gave the smallest finest potential error: 0.048%, against
0.146% with `RefineMesh` and 0.082% with independent meshes of the same size. On the two-layer
octant, six different coarse meshes (four sizes, and the Frontal and MMG meshers) all gave
finest-pair orders within 1.9% of theory, rising steadily from level to level. On slice 5b's
spherical shell, three levels keep every surface node on its sphere to rounding (9e-16 mm) and
0.026% of the elements below a radius ratio of 0.3, with the worst at 0.20 after three levels.

These numbers come from scratch programs written during the investigation. They will be replaced
by the committed refinement studies' own results, in a table with independent meshes,
`RefineMesh` and careful nesting side by side, when the studies move to careful nesting
(milestone 3, slice 5).

## The method

`ets::test::refineNested(mesh, projections)` (`tests/support/NestedRefinement.hpp`) refines a
`TetrahedralMesh` once, in memory. `projections` maps the names of surface regions to functions
that move a point onto that region's exact surface; `ets::test::projectOntoSphere` and
`ets::test::projectOntoCylinder` (`tests/support/SurfaceProjections.hpp`) provide the analytic
ones the benchmarks need.

1. **Nodes.** Every node keeps its index and position. Each edge of the mesh gets one new node at
   its midpoint, @f$ \mathbf m_{ij} = (\mathbf x_i + \mathbf x_j)/2 @f$, shared by every element
   around the edge.
2. **Projection.** A new node on an edge of a triangle in a projected surface region moves to the
   projection of its midpoint, @f$ \mathbf m_{ij} \mapsto P(\mathbf m_{ij}) @f$. For a sphere of
   centre @f$ \mathbf c @f$ and radius @f$ r @f$,
   @f[ P(\mathbf x) = \mathbf c + r\,\frac{\mathbf x-\mathbf c}{|\mathbf x-\mathbf c|}, @f]
   and for a cylinder through @f$ \mathbf a @f$ with unit axis @f$ \hat{\mathbf n} @f$, writing
   @f$ \mathbf d = \mathbf x - \mathbf a @f$ and @f$ \mathbf d_\perp = \mathbf d - (\mathbf d\cdot
   \hat{\mathbf n})\hat{\mathbf n} @f$,
   @f[ P(\mathbf x) = \mathbf a + (\mathbf d\cdot\hat{\mathbf n})\,\hat{\mathbf n}
       + r\,\frac{\mathbf d_\perp}{|\mathbf d_\perp|}. @f]
   Only edges of the surface's own triangles move. An edge whose two ends lie on the surface but
   which crosses the volume (a chord) stays straight: moving its node would fold the elements
   around it. Midpoints on flat surfaces already lie on them and need no projection. A curved
   interface between two materials must therefore be a surface region of the coarse mesh, given
   a `Natural` condition (continuity, D-152) in the solve.
3. **Tetrahedra.** Each tetrahedron is split into eight: the four corner tetrahedra, each with one
   original node and the three new nodes on its edges, and four around the inner octahedron's
   shortest diagonal, the segment joining the midpoints of two opposite edges. The children of a
   parent all have an eighth of its volume (before any projection), keep its region and its
   orientation.
4. **Triangles.** Each boundary triangle is split into four in its own region, using the same new
   nodes, so the surfaces stay conforming with the tetrahedra.
5. **Checks.** A projection for a region the mesh lacks, for a volume region, or for two surfaces
   that share an edge is rejected with `std::invalid_argument`. The refined mesh is built through
   the `TetrahedralMesh` constructor, so a projection that folds an element over fails loudly as
   `MeshValidationError` (`InvertedTetrahedron`) instead of giving a tangled mesh.

**Why the shortest diagonal.** The corner tetrahedra are similar to their parent, so only the
octahedron's cut can change the shapes. Cutting along the shortest of its three diagonals is the
usual choice for keeping the children close to the parent's shape. Bey (1995) shows that a
consistent choice of diagonal keeps all descendants in at most three similarity classes, so
their quality cannot drift; for the shortest-diagonal rule no such bound is claimed here, and the
quality is measured instead (above). Bey's result is cited from the literature and was not
reviewed in full text for this page.

## When the orders are smooth

On careful-nesting meshes the observed orders rise steadily towards the theoretical ones, and D-164
requires that: no order may fall by more than 0.03 from one pair of meshes to the next. That holds
when:

- **The coarse mesh is good and the refinement is self-similar.** Careful nesting cannot improve a
  coarse mesh's worst elements; it keeps them. A coarse mesh with a few poor elements carries them,
  smaller, to every level.
- **The geometry is exact at every level.** Flat faces are exact automatically. Curved analytic
  surfaces (spheres, cylinders, ellipsoids) need their projection. CAD surfaces need a projection
  onto the CAD model, which Gmsh can do. A surface known only as triangles (STL, or a segmented
  medical image) has no finer exact surface: the refined mesh converges to the faceted object, and
  against the smooth object's solution the error stops falling once @f$ h @f$ reaches the facets'
  size.
- **The solution is smooth in each region.** Regularity, not geometry, then sets the limit. A
  convex hull is a polyhedron, so its faces are exact under nesting; as the outer boundary of the
  domain its angles are below π and the orders 2, 1, 2 still hold. As an electrode inside the
  domain it gives re-entrant edges, where the domain's interior angle @f$ \omega @f$ exceeds π. Near
  such an edge the potential behaves as @f$ r^{\pi/\omega} @f$, so the energy-norm error falls as
  @f$ h^{\pi/\omega} @f$ and the capacitance error as @f$ h^{2\pi/\omega} @f$ (Grisvard, 1985,
  cited from the literature). For a cube electrode, @f$ \omega = 3\pi/2 @f$ and the capacitance
  order is 4/3: careful nesting of an octant gave capacitance orders of 1.39 and then 1.37,
  approaching 4/3 smoothly. The orders are still smooth, but towards a lower target, so such a
  benchmark sets its own theoretical order (D-164; G4 and M6 in the Accuracy gaps section of the
  project plan). Materials meeting at corners or edges behave the same way.

## The rule {#careful-nesting-rule}

- **In ets's tests and benchmarks** (required, D-163): every refinement study refines its coarsest
  Gmsh mesh by careful nesting, with every curved boundary and interface a projected surface region.
- **In a user's own convergence study** (recommended): users supply their meshes (D-15), and
  `refineNested` is test support, not part of the installed library. To check a model's mesh
  convergence, make a family that keeps the coarse nodes, places new boundary and interface nodes
  on the exact surfaces, and splits elements by a fixed rule that keeps their shape. Gmsh's
  `RefineMesh` does the first two but lowers element quality (above), so its observed orders
  approach theory more slowly; independent meshes make the observed order depend on the mesh
  family. Use at least four levels, so that three orders show whether they have become constant.

## References

Read in full text for D-163 and D-164:

- Z. Chen and J. Zou, *Finite element methods and their convergence for elliptic and parabolic
  interface problems*, Numerische Mathematik 79 (1998) 175–202.
- J. Li, J. M. Melenk, B. Wohlmuth and J. Zou, *Optimal convergence of higher order finite element
  methods for elliptic interface problems*, ASC Report 13/2008, Vienna University of Technology;
  published as *Optimal a priori estimates for higher order finite elements for elliptic interface
  problems*, Applied Numerical Mathematics 60 (2010) 19–37 (doi:10.1016/j.apnum.2009.08.005, as
  listed by Xu and Zhang). Theorem, example and remark numbers on this page are the report's.
- J. Xu and S. Zhang, *Optimal finite element methods for interface problems*, plenary paper of
  the 22nd International Conference on Domain Decomposition Methods (DD22).
- W. L. Oberkampf and T. G. Trucano, *Design of and comparison with verification and validation
  benchmarks*, Sandia National Laboratories.

Cited from the literature, not reviewed in full text:

- J. H. Bramble and J. T. King, *A finite element method for interface problems in domains with
  smooth boundaries and interfaces*, Advances in Computational Mathematics 6 (1996) 109–138
  (doi:10.1007/BF02127700, as listed by Xu and Zhang).
- J. Bey, *Tetrahedral grid refinement*, Computing 55 (1995) 355–378.
- P. Grisvard, *Elliptic Problems in Nonsmooth Domains*, Pitman, 1985 (cited by Chen and Zou).
