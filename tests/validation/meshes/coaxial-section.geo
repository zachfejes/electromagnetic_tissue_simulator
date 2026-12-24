// A section of coaxial cylinders of radii 1 mm and 2 mm, 2 mm long, along the z axis (lengths in
// mm; read with a length scale of 1e-3). Volume "dielectric"; surfaces "inner" (r = 1 mm),
// "outer" (r = 2 mm) and "ends" (the two annular caps at z = 0 and z = 2 mm, given the natural
// condition, so the 2D answer is exact; D-143). Meshed at build time by ets_add_gmsh_mesh
// (D-159); the refinement study refines this mesh by careful nesting (D-163).
SetFactory("OpenCASCADE");

// Largest element edge, in mm: the coarse mesh the per-PR tests use, and the refinement study's
// coarsest level.
meshSize = 0.5;

innerRadius = 1.0;
outerRadius = 2.0;
length = 2.0;
// Margin for picking entities by bounding box, in mm.
margin = 1e-3;

Cylinder(1) = {0, 0, 0, 0, 0, length, outerRadius};
Cylinder(2) = {0, 0, 0, 0, 0, length, innerRadius};
BooleanDifference(3) = { Volume{1}; Delete; }{ Volume{2}; Delete; };

// The boolean renumbers the surfaces, so pick each by its bounding box.
ends() = Surface In BoundingBox{-outerRadius - margin, -outerRadius - margin, -margin,
                                outerRadius + margin, outerRadius + margin, margin};
ends() += Surface In BoundingBox{-outerRadius - margin, -outerRadius - margin, length - margin,
                                 outerRadius + margin, outerRadius + margin, length + margin};
inner() = Surface In BoundingBox{-innerRadius - margin, -innerRadius - margin, -margin,
                                 innerRadius + margin, innerRadius + margin, length + margin};
outer() = Surface In BoundingBox{-outerRadius - margin, -outerRadius - margin, -margin,
                                 outerRadius + margin, outerRadius + margin, length + margin};
outer() -= inner();
outer() -= ends();

Physical Volume("dielectric") = {3};
Physical Surface("inner") = {inner()};
Physical Surface("outer") = {outer()};
Physical Surface("ends") = {ends()};

Mesh.MeshSizeMax = meshSize;
