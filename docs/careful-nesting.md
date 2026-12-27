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
elements, so the constants of property 2 change between levels by chance. The observed order then
depends on the mesh family as well as on the code: below, the same meshing script passes D-164 on
two benchmarks and fails it on the third, and in slice 5c's investigation the concentric spheres
meshed by a second script gave finest-pair orders of 1.84, 0.92 and 1.76 against their own
family's 2.03, 1.00 and 2.01, at the same finest errors.

**Gmsh's `RefineMesh`** keeps every node and moves new boundary nodes onto the CAD surface, so
property 1 holds. Its split rule lowers the element quality at the first split, as much away from
the curved surfaces as on them, so the cause is the split, not the projection: the worst radius
ratio (@f$ 3 r_\text{in}/R_\text{circ} @f$, 1 for a regular tetrahedron) falls from 0.30 to 0.04 or
0.05, and 4% to 6% of the elements are then below 0.3. Property 2 fails, and the orders approach
theory slowly.

**Careful nesting** keeps both properties.

## The three compared on ets's benchmarks {#careful-nesting-comparison}

The three committed refinement studies (@ref validation), each refined three times from its
build's coarse mesh by each method. Independent meshes appear twice: with the meshing size halved
at each level, the usual way to make them, and with the size chosen so that each level has
careful nesting's number of nodes (to within 0.5%), so that their errors can be compared with
careful nesting's directly. Careful nesting is the studies' own result; the other two
were measured on the same coarse meshes as described [below](#careful-nesting-how-compared).
Orders are the finest pair's, for the potential, field and capacitance, against the theoretical
2, 1 and 2; the largest dip is the largest fall from one pair's order to the next (D-164 allows
0.03); quality is that of the finest mesh.

| Benchmark | Method | Finest-pair orders | Largest dip | Finest errors (φ, E, C) | Finest nodes | Worst quality; below 0.3 | D-164 |
|---|---|---|---|---|---|---|---|
| Concentric spheres | Independent meshes, size halved | 2.03, 1.00, 2.01 | none | 0.21%, 4.6%, 0.13% | 98 737 | 0.25; 0.001% | met |
| | Independent meshes, nodes matched | 2.01, 0.99, 2.00 | none | 0.16%, 4.0%, 0.10% | 143 119 | 0.001; 0.001% | met |
| | Gmsh `RefineMesh` | 1.74, 0.91, 1.77 | none | 0.38%, 5.4%, 0.22% | 142 566 | 0.047; 5.4% | **not met** (orders) |
| | Careful nesting | 1.97, 0.99, 1.98 | none | 0.099%, 3.4%, 0.051% | 142 566 | 0.20; 0.026% | met |
| Two-layer spheres (octant) | Independent meshes, size halved | 2.03, 1.00, 2.04 | 0.23 (C), 0.044 (E) | 0.073%, 2.5%, 0.036% | 98 900 | 0.21; 0.001% | **not met** (dips) |
| | Independent meshes, nodes matched | 2.01, 1.00, 1.99 | none | 0.055%, 2.2%, 0.027% | 150 728 | 0.25; 0.001% | met |
| | Gmsh `RefineMesh` | 1.77, 0.92, 1.80 | none | 0.13%, 2.9%, 0.061% | 150 417 | 0.042; 5.1% | **not met** (orders) |
| | Careful nesting | 1.97, 1.00, 1.99 | none | 0.046%, 2.0%, 0.020% | 150 417 | 0.25; 0.072% | met |
| Coaxial section | Independent meshes, size halved | 2.02, 0.99, 1.97 | under 0.001 | 0.082%, 2.5%, 0.038% | 65 282 | 0.28; 0.001% | met |
| | Independent meshes, nodes matched | 1.98, 0.98, 1.93 | none | 0.063%, 2.2%, 0.030% | 96 112 | 0.24; 0.001% | met |
| | Gmsh `RefineMesh` | 1.76, 0.93, 1.80 | none | 0.15%, 2.8%, 0.054% | 95 712 | 0.040; 6.3% | **not met** (orders) |
| | Careful nesting | 1.99, 1.00, 2.00 | none | 0.048%, 2.0%, 0.017% | 95 712 | 0.18; 0.10% | met |

What the table shows:

- **Careful nesting meets D-164 on all three**, with orders rising steadily towards theory (for
  example 1.91, 1.94, 1.97 for the concentric spheres' potential). On the same numbers of nodes
  as `RefineMesh`, its potential and capacitance errors are three to four times smaller, and its
  field errors about 1.5 times smaller.
- **`RefineMesh` fails on all three**: its finest-pair orders, 1.74 to 1.80 for the potential and
  capacitance and 0.91 to 0.93 for the field, are still climbing. Its errors are the largest of the
  three at every level after the coarse one, though its meshes have exactly as many nodes as
  careful nesting's.
- **Independent meshes reach theory on the finest pair, but whether they meet D-164 depends on
  the family.** With the size halved, the two-layer spheres' capacitance order fell from 1.78 to
  1.55 before rising to 2.04, a dip D-164 rejects; with sizes a few per cent different, chosen to
  match careful nesting's node counts, the same benchmark's orders rose steadily and met it. On
  all six families the first pair's orders were below theory, some far below (as low as 1.13,
  0.73 and 0.99 for the concentric spheres), so the observed order says little until the finest
  pair. Halving
  the meshing size does not quite halve the mean element size, so the halved families' finest
  meshes have about two thirds of careful nesting's nodes.
- **At equal numbers of nodes, careful nesting's errors are the smaller** on every benchmark and
  measure: the potential's by 1.2 to 1.6 times, the field's by 1.1 to 1.2 times and the
  capacitance's by 1.4 to 2.0 times, against the matched independent meshes. Fresh meshing does
  not guarantee quality either: the matched concentric spheres' finest mesh has one element with
  a radius ratio of 0.001.

On the coarse meshes themselves the worst radius ratio is 0.30 for all three benchmarks. Careful
nesting lowers it slowly (to 0.18 to 0.25 after three levels, with at most 0.1% of the elements
below 0.3), because the octahedron's cut makes children that are not all similar to the parent;
`RefineMesh` lowers it to 0.04 to 0.05 at the first split. Every surface node of a careful-nesting
mesh lies on its exact surface to rounding (9e-16 mm on the concentric spheres after three
levels).

### How the comparison was made {#careful-nesting-how-compared}

All three methods start from the same coarse mesh, the one the build makes from each benchmark's
`.geo` script (byte for byte), and are solved and measured by the benchmark's own code
(`errorsOf(solve(mesh))`), in a Release build. Careful nesting's numbers are the committed
studies' own, which a Release build reproduces to every printed digit. The other two were made
with Gmsh 4.15.2's Python API, single-threaded, from the same scripts:

- **`RefineMesh`**: `gmsh.open(geo)`, `gmsh.model.mesh.generate(3)`, then
  `gmsh.model.mesh.refine()` once per level, writing each level. Its levels have exactly the node
  counts of careful nesting's.
- **Independent meshes**: for each level, `gmsh.open(geo)`, the option `Mesh.MeshSizeMax` set to
  the coarse size halved once per level (0.5, 0.25, 0.125, 0.0625 mm for the spheres and the coax;
  0.25 to 0.03125 mm for the octant), then `gmsh.model.mesh.generate(3)`. For the matched
  families, the size was searched (stepping along the node count's @f$ h^{-3} @f$ law, then
  bisecting where the count jumps) until the node count was within 0.5% of careful nesting's;
  the largest edges found were 0.231, 0.112 and 0.0549 mm for the spheres, 0.114, 0.0551 and
  0.0269 mm for the octant, and 0.231, 0.112 and 0.0546 mm for the coax.

These measurements are recorded here and not repeated in CI: the studies' own criteria are what
CI checks.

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
quality is measured instead ([the comparison](#careful-nesting-comparison)). Bey's result is cited from the literature and was not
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
  `RefineMesh` does the first two but lowers element quality, so its observed orders approach
  theory more slowly; independent meshes make the observed order depend on the mesh family (see
  [the comparison](#careful-nesting-comparison)). Use at least four levels, so that three orders
  show whether they have become constant.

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

Not reviewed in full (labels as in the sources register, `docs/references.md`, D-170):

- J. H. Bramble and J. T. King, *A finite element method for interface problems in domains with
  smooth boundaries and interfaces*, Advances in Computational Mathematics 6 (1996) 109–138
  (doi:10.1007/BF02127700, as listed by Xu and Zhang) [secondary, via Xu and Zhang].
- J. Bey, *Tetrahedral grid refinement*, Computing 55 (1995) 355–378 [from memory].
- P. Grisvard, *Elliptic Problems in Nonsmooth Domains*, Pitman, 1985 [secondary, via Chen and Zou].
