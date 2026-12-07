# `.vtu` fixtures

Expected output of the `.vtu` writer (`tests/unit/core/VtuWriterTest.cpp`).

- `two-regions.vtu`: the golden file (D-111). It was written by hand from the layout in D-108, not produced by the writer, and reviewed before the writer matched it. The mesh is the test file's `twoRegionMesh()`: 5 nodes and 2 tetrahedra in the volume regions `copper` and `air`, with the surface region `terminal` between them in the mesh's region list, so the file's region numbers (0, 1) differ from the mesh's (0, 2). It has one point field and two cell fields, one of them a vector.
- It was checked with VTK 9.7.2's `vtkXMLUnstructuredGridReader` (the reader ParaView uses), which loads it without errors or warnings and reads back every array, value and region name. The writer's output for a rotated, perturbed generated box, with escaped field names, multi-byte UTF-8 region names and subnormal values, was checked the same way, with every coordinate read back bit for bit.
