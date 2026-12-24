// One octant (x, y, z ≥ 0) of two concentric dielectric layers between spheres of radii 1 mm and
// 2 mm, meeting at 1.5 mm (lengths in mm; read with a length scale of 1e-3). Volumes
// "inner-layer" (1 to 1.5 mm) and "outer-layer" (1.5 to 2 mm); surfaces "inner" (r = 1 mm),
// "interface" (r = 1.5 mm, between the layers), "outer" (r = 2 mm), and the cut planes
// "symmetry-x" (x = 0), "symmetry-y" (y = 0) and "symmetry-z" (z = 0). The interface is a
// physical surface so that careful nesting can place its new nodes on the exact sphere (D-163);
// the octant is the whole problem reduced by its symmetry (D-165). Meshed at build time by
// ets_add_gmsh_mesh (D-159); the refinement study refines this mesh by careful nesting.
SetFactory("OpenCASCADE");

// Largest element edge, in mm: half the thickness of each layer, so even the coarsest mesh has
// two elements across each.
meshSize = 0.25;

innerRadius = 1.0;
interfaceRadius = 1.5;
outerRadius = 2.0;
// Margin for picking entities by bounding box, in mm.
margin = 1e-3;

// Octants of three balls (polar angle 0 to π/2, azimuth 0 to π/2), cut into two shells that
// share the interface.
Sphere(1) = {0, 0, 0, outerRadius, 0, Pi/2, Pi/2};
Sphere(2) = {0, 0, 0, interfaceRadius, 0, Pi/2, Pi/2};
Sphere(3) = {0, 0, 0, innerRadius, 0, Pi/2, Pi/2};
BooleanDifference(4) = { Volume{1}; Delete; }{ Volume{2}; };
BooleanDifference(5) = { Volume{2}; Delete; }{ Volume{3}; Delete; };
// Merges the two shells' copies of the interface into one shared surface.
Coherence;

// The booleans renumber the entities, so pick each by its bounding box.
lo = -margin;
inner() = Surface In BoundingBox{lo, lo, lo, innerRadius + margin, innerRadius + margin,
                                 innerRadius + margin};
withinInterface() = Surface In BoundingBox{lo, lo, lo, interfaceRadius + margin,
                                           interfaceRadius + margin, interfaceRadius + margin};
everything() = Surface In BoundingBox{lo, lo, lo, outerRadius + margin, outerRadius + margin,
                                      outerRadius + margin};
symmetryX() = Surface In BoundingBox{lo, lo, lo, margin, outerRadius + margin,
                                     outerRadius + margin};
symmetryY() = Surface In BoundingBox{lo, lo, lo, outerRadius + margin, margin,
                                     outerRadius + margin};
symmetryZ() = Surface In BoundingBox{lo, lo, lo, outerRadius + margin, outerRadius + margin,
                                     margin};
planes() = {symmetryX(), symmetryY(), symmetryZ()};

interface() = withinInterface();
interface() -= inner();
interface() -= planes();
outer() = everything();
outer() -= withinInterface();
outer() -= planes();
inner() -= planes();

innerLayer() = Volume In BoundingBox{lo, lo, lo, interfaceRadius + margin,
                                     interfaceRadius + margin, interfaceRadius + margin};
outerLayer() = Volume In BoundingBox{lo, lo, lo, outerRadius + margin, outerRadius + margin,
                                     outerRadius + margin};
outerLayer() -= innerLayer();

Physical Volume("inner-layer") = {innerLayer()};
Physical Volume("outer-layer") = {outerLayer()};
Physical Surface("inner") = {inner()};
Physical Surface("interface") = {interface()};
Physical Surface("outer") = {outer()};
Physical Surface("symmetry-x") = {symmetryX()};
Physical Surface("symmetry-y") = {symmetryY()};
Physical Surface("symmetry-z") = {symmetryZ()};

Mesh.MeshSizeMax = meshSize;
