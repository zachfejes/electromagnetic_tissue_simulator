// One eighth of a cubic box around two conducting spheres at +V/2 and -V/2 (lengths in mm; read
// with a length scale of 1e-3). The spheres have radius 1 mm and centres 4 mm apart on the x axis,
// at x = -2 and x = 2 mm; the box, of side boxSide, is centred between them. This is the part
// x, y, z >= 0, holding a quarter of the +V/2 sphere (D-165):
//   "air"        the volume;
//   "sphere"     the quarter sphere, centre (2, 0, 0);
//   "midplane"   x = 0, between the spheres: 0 V by antisymmetry;
//   "symmetry-y" y = 0 and "symmetry-z" z = 0, mirror planes through the axis: natural;
//   "outer"      the box's outer faces, x, y, z = boxSide / 2: grounded or natural.
// Meshed at build time by ets_add_gmsh_mesh (D-159), once per box size with boxSide set; the
// refinement study refines each by careful nesting (D-163).
SetFactory("OpenCASCADE");

// The box's side, in mm: 16 mm, four times the spacing, unless set (`-setnumber boxSide`).
If (!Exists(boxSide))
  boxSide = 16;
EndIf

sphereRadius = 1.0;
centre = 2.0;   // distance of the sphere's centre from the mid-plane
half = boxSide / 2;
// Margin for picking entities by bounding box, in mm.
margin = 1e-3;

Box(1) = {0, 0, 0, half, half, half};
Sphere(2) = {centre, 0, 0, sphereRadius};
BooleanDifference(3) = { Volume{1}; Delete; }{ Volume{2}; Delete; };

// The boolean renumbers the surfaces, so pick each by its bounding box.
sphere() = Surface In BoundingBox{centre - sphereRadius - margin, -margin, -margin,
                                  centre + sphereRadius + margin, sphereRadius + margin,
                                  sphereRadius + margin};
midplane() = Surface In BoundingBox{-margin, -margin, -margin, margin, half + margin, half + margin};
symmetryY() = Surface In BoundingBox{-margin, -margin, -margin, half + margin, margin, half + margin};
symmetryZ() = Surface In BoundingBox{-margin, -margin, -margin, half + margin, half + margin, margin};
outer() = Surface{:};
outer() -= sphere();
outer() -= midplane();
outer() -= symmetryY();
outer() -= symmetryZ();

Physical Volume("air") = {3};
Physical Surface("sphere") = {sphere()};
Physical Surface("midplane") = {midplane()};
Physical Surface("symmetry-y") = {symmetryY()};
Physical Surface("symmetry-z") = {symmetryZ()};
Physical Surface("outer") = {outer()};

// A graded mesh: 0.25 mm at the sphere, growing to boxSide / 8 at the outer faces, so the far
// field, which varies slowly, costs few elements.
Field[1] = Distance;
Field[1].SurfacesList = {sphere()};
Field[1].Sampling = 60;
Field[2] = Threshold;
Field[2].InField = 1;
Field[2].SizeMin = 0.25;
Field[2].SizeMax = boxSide / 8;
Field[2].DistMin = 0.2;
Field[2].DistMax = half;
Background Field = 2;
Mesh.MeshSizeExtendFromBoundary = 0;
Mesh.MeshSizeFromPoints = 0;
Mesh.MeshSizeFromCurvature = 0;
