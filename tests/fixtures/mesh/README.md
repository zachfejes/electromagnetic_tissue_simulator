# Mesh fixtures

Test inputs for the `.msh` reader (`tests/unit/core/MshReaderTest.cpp`).

- **Hand-written** (D-66): every other file here. `two-tetrahedra.msh` is the reference mesh; the variants (`two-tetrahedra-*.msh`), `ungrouped-triangle.msh`, the `error-*.msh` files (malformed) and the `invalid-*.msh` files (valid `.msh` that breaks a mesh rule) each differ from it by one change. Gmsh 4.15.2 was used to confirm that the valid and `invalid-*` files are files Gmsh itself reads.
- **Written by Gmsh**: `gmsh-written-box.msh`, so the reader is also tested against genuine Gmsh output. It was made by generating the box in `gmshWrittenBoxSpec()` with `ets::generateBoxMesh`, loading it into Gmsh 4.15.2 through Gmsh's Python API (one discrete entity and physical group per region), and saving with `Mesh.MshFileVersion = 4.1` and `Mesh.Binary = 0`.
