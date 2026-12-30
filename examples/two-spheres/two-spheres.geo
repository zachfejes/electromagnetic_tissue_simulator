// Two conducting spheres of different sizes inside a grounded cubic box (the two-sphere example,
// D-173). Lengths in mm; the example reads the mesh with a length scale of 1e-3 to get metres.
//   "air"           the volume between the spheres and the box;
//   "large-sphere"  radius 1 mm, centred at (-2, 0, 0);
//   "small-sphere"  radius 0.5 mm, centred at (2, 0, 0);
//   "box"           the box's six faces, side 320 mm (80 times the spheres' spacing), centred
//                   at the origin.
// The spheres' insides are not meshed: a conductor's potential is the same throughout, so only
// its surface enters the problem.
// Mesh it with: gmsh -3 -nt 1 -format msh41 two-spheres.geo -o two-spheres.msh
SetFactory("OpenCASCADE");

boxSide = 320;
largeRadius = 1.0;
smallRadius = 0.5;
largeCentre = -2.0;
smallCentre = 2.0;
// Margin for picking surfaces by bounding box, in mm.
margin = 1e-3;

Box(1) = {-boxSide / 2, -boxSide / 2, -boxSide / 2, boxSide, boxSide, boxSide};
Sphere(2) = {largeCentre, 0, 0, largeRadius};
Sphere(3) = {smallCentre, 0, 0, smallRadius};
BooleanDifference(4) = { Volume{1}; Delete; }{ Volume{2, 3}; Delete; };

// The boolean renumbers the surfaces, so pick each sphere by its bounding box.
large() = Surface In BoundingBox{largeCentre - largeRadius - margin, -largeRadius - margin,
                                 -largeRadius - margin, largeCentre + largeRadius + margin,
                                 largeRadius + margin, largeRadius + margin};
small() = Surface In BoundingBox{smallCentre - smallRadius - margin, -smallRadius - margin,
                                 -smallRadius - margin, smallCentre + smallRadius + margin,
                                 smallRadius + margin, smallRadius + margin};
box() = Surface{:};
box() -= large();
box() -= small();

Physical Volume("air") = {4};
Physical Surface("large-sphere") = {large()};
Physical Surface("small-sphere") = {small()};
Physical Surface("box") = {box()};

// A graded mesh: elements 0.05 mm across at the spheres, growing by 0.2 mm per mm of distance
// from them, so the far field, which varies slowly, costs few elements. The growth rate sets most
// of the capacitance's error: at 0.3 mm per mm it is twice as large, and refining at the spheres
// alone barely changes it.
Field[1] = Distance;
Field[1].SurfacesList = {large(), small()};
Field[1].Sampling = 80;
Field[2] = MathEval;
Field[2].F = "0.05 + 0.2 * F1";
// Around the spheres, in the 9 mm x 5 mm x 5 mm box the documentation's picture is drawn in (a cut
// at z = 0 through it), elements are at most 0.2 mm across, so the equipotentials there are drawn
// from small elements. The mesh is the smaller of the two sizes.
Field[3] = Box;
Field[3].VIn = 0.2;
Field[3].VOut = 1e6;
Field[3].XMin = -4.5;
Field[3].XMax = 4.5;
Field[3].YMin = -2.5;
Field[3].YMax = 2.5;
Field[3].ZMin = -2.5;
Field[3].ZMax = 2.5;
Field[4] = Min;
Field[4].FieldsList = {2, 3};
Background Field = 4;
Mesh.MeshSizeExtendFromBoundary = 0;
Mesh.MeshSizeFromPoints = 0;
Mesh.MeshSizeFromCurvature = 0;
