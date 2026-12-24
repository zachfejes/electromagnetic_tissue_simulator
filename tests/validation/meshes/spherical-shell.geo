// A spherical shell between radii 1 mm and 2 mm (lengths in mm; read with a length scale of
// 1e-3). Volume "dielectric"; surfaces "inner" (r = 1 mm) and "outer" (r = 2 mm). Element size
// set by meshSize below. Meshed at build time by ets_add_gmsh_mesh (D-159); the refinement study
// refines this mesh by careful nesting (D-163).
SetFactory("OpenCASCADE");

// Largest element edge, in mm: the coarse mesh the per-PR tests use, and the refinement study's
// coarsest level.
meshSize = 0.5;

innerRadius = 1.0;
outerRadius = 2.0;

Sphere(1) = {0, 0, 0, outerRadius};
Sphere(2) = {0, 0, 0, innerRadius};
BooleanDifference(3) = { Volume{1}; Delete; }{ Volume{2}; Delete; };

// The boolean renumbers the surfaces, so pick each sphere by its bounding box.
outer() = Surface In BoundingBox{-outerRadius - 0.01, -outerRadius - 0.01, -outerRadius - 0.01,
                                 outerRadius + 0.01, outerRadius + 0.01, outerRadius + 0.01};
inner() = Surface In BoundingBox{-innerRadius - 0.01, -innerRadius - 0.01, -innerRadius - 0.01,
                                 innerRadius + 0.01, innerRadius + 0.01, innerRadius + 0.01};
outer() -= inner();

Physical Volume("dielectric") = {3};
Physical Surface("inner") = {inner()};
Physical Surface("outer") = {outer()};

Mesh.MeshSizeMax = meshSize;
