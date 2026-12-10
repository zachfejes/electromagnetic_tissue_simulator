# Class diagrams {#class_diagrams}

These diagrams show the public API of `ets::core` as implemented so far: the types,
how they hold each other, and which functions create or use them. Free functions
are drawn as `<<function>>` boxes. Internal helpers in `ets::detail` are left out.
The PlantUML sources are part of this page (`docs/class-diagrams.md`); update them
in the same change as the API they show.

## Mesh data model

An immutable `TetrahedralMesh` owns its nodes, elements and regions; its
constructor checks every invariant (D-62, D-70, D-71). Elements refer to nodes
and regions by index (`NodeIndex`, `RegionIndex`, both `std::uint32_t`).

@startuml
hide empty members
skinparam classAttributeIconSize 0

class TetrahedralMesh {
  +TetrahedralMesh(nodes, tetrahedra, boundaryTriangles, regions)
  +nodes() : span<const Vector3>
  +tetrahedra() : span<const Tetrahedron>
  +boundaryTriangles() : span<const Triangle>
  +regions() : span<const Region>
  +findRegion(name) : optional<RegionIndex>
}
class Vector3 <<struct>> {
  +x : double
  +y : double
  +z : double
}
class Tetrahedron <<struct>> {
  +nodes : array<NodeIndex, 4>
  +region : RegionIndex
}
class Triangle <<struct>> {
  +nodes : array<NodeIndex, 3>
  +region : RegionIndex
}
class Region <<struct>> {
  +name : string
  +kind : RegionKind
  +gmshTag : optional<int>
}
enum RegionKind {
  Volume
  Surface
}

TetrahedralMesh *-- "1..*" Vector3 : nodes (m)
TetrahedralMesh *-- "1..*" Tetrahedron
TetrahedralMesh *-- "*" Triangle : boundaryTriangles
TetrahedralMesh *-- "1..*" Region
Region --> RegionKind
Tetrahedron ..> Region : region index\n(a Volume)
Triangle ..> Region : region index\n(a Surface)
Tetrahedron ..> Vector3 : 4 node indices
Triangle ..> Vector3 : 3 node indices
@enduml

## Errors

Every exception the library throws derives from `ets::Error` (D-58, D-83, D-88,
D-92). Errors about input files carry a `FileLocation` (D-86).

@startuml
hide empty members
skinparam classAttributeIconSize 0

class "std::runtime_error" as RuntimeError
class Error
class FileError
class InvalidArgumentError
class MeshFormatError {
  +fileLocation() : const FileLocation&
}
class MeshValidationError {
  +reason() : Reason
  +item() : Item
  +index() : size_t
  +fileLocation() : const optional<FileLocation>&
}
enum "MeshValidationError::Reason" as Reason {
  NoTetrahedra
  NodeIndexOutOfRange
  RegionIndexOutOfRange
  RegionKindMismatch
  EmptyRegionName
  InvalidUtf8RegionName
  ControlCharacterInRegionName
  DuplicateRegionName
  EmptyRegion
  NonFiniteCoordinate
  UnusedNode
  TriangleNotOnTetrahedronFace
  InvertedTetrahedron
  DegenerateTetrahedron
  UngroupedTetrahedron
  ElementInSeveralGroups
  UnnamedGroup
}
enum "MeshValidationError::Item" as Item {
  Mesh
  Node
  Tetrahedron
  Triangle
  Region
}
class ScenarioMismatchError {
  +missingMaterials() : const vector<string>&
  +missingBoundaries() : const vector<string>&
  +wrongKind() : const vector<string>&
  +unusedRegions() : const vector<string>&
}
class "ScenarioMismatchError::Mismatches" as Mismatches <<struct>> {
  +missingMaterials : vector<string>
  +missingBoundaries : vector<string>
  +wrongKind : vector<string>
  +unusedRegions : vector<string>
}
class FileLocation <<struct>> {
  +path : filesystem::path
  +line : optional<uint64_t>
  +gmshTag : optional<uint64_t>
}

RuntimeError <|-- Error
Error <|-- FileError
Error <|-- InvalidArgumentError
Error <|-- MeshFormatError
Error <|-- MeshValidationError
Error <|-- ScenarioMismatchError
MeshFormatError *-- "1" FileLocation
MeshValidationError *-- "0..1" FileLocation
MeshValidationError --> Reason
MeshValidationError --> Item
ScenarioMismatchError *-- "1" Mismatches
@enduml

## Box mesh generator

`generateBoxMesh` builds a layered box from a `BoxMeshSpec`, optionally perturbed
and then transformed (FR-14, D-79 to D-82, D-85).

@startuml
hide empty members
skinparam classAttributeIconSize 0

class BoxMeshSpec <<struct>> {
  +minCorner : Vector3
  +layerAxis : Axis
  +layers : vector<BoxLayer>
  +crossSectionSize : array<double, 2>
  +crossSectionCells : array<uint32_t, 2>
  +transform : optional<BoxTransform>
  +perturbation : optional<BoxPerturbation>
}
class BoxLayer <<struct>> {
  +name : string
  +thickness : double
  +cells : uint32_t
}
class BoxTransform <<struct>> {
  +rotationAxis : Vector3
  +rotationAngle : double
  +translation : Vector3
}
class BoxPerturbation <<struct>> {
  +fraction : double
  +seed : uint64_t
}
enum Axis {
  X
  Y
  Z
}
class Vector3 <<struct>>
class TetrahedralMesh
class generateBoxMesh <<function>> {
  +generateBoxMesh(spec) : TetrahedralMesh
}

BoxMeshSpec *-- "1..*" BoxLayer
BoxMeshSpec *-- "0..1" BoxTransform
BoxMeshSpec *-- "0..1" BoxPerturbation
BoxMeshSpec --> Axis : layerAxis
BoxMeshSpec *-- Vector3 : minCorner
BoxTransform *-- Vector3 : axis, translation
generateBoxMesh ..> BoxMeshSpec : reads
generateBoxMesh ..> TetrahedralMesh : creates
@enduml

## Reading, checking and writing meshes

Meshes come from Gmsh files or the generator, are checked against the names a
scenario uses, and are written with result fields for ParaView (FR-11 to FR-13).

@startuml
hide empty members
skinparam classAttributeIconSize 0

class TetrahedralMesh
class readMsh <<function>> {
  +readMsh(path, lengthScale = 1.0) : TetrahedralMesh
}
class checkMeshAgainstScenario <<function>> {
  +checkMeshAgainstScenario(mesh, materialNames, boundaryNames)
}
class writeVtu <<function>> {
  +writeVtu(path, mesh, fields, encoding = Ascii)
}
class VtuField <<struct>> {
  +name : string
  +location : FieldLocation
  +components : int
  +values : vector<double>
}
enum FieldLocation {
  Point
  Cell
}
enum VtuEncoding {
  Ascii
  Binary
}
class MeshFormatError
class MeshValidationError
class FileError
class InvalidArgumentError
class ScenarioMismatchError

readMsh ..> TetrahedralMesh : creates
readMsh ..> MeshFormatError : throws
readMsh ..> MeshValidationError : throws
readMsh ..> FileError : throws
readMsh ..> InvalidArgumentError : throws
checkMeshAgainstScenario ..> TetrahedralMesh : reads
checkMeshAgainstScenario ..> ScenarioMismatchError : throws
checkMeshAgainstScenario ..> InvalidArgumentError : throws
writeVtu ..> TetrahedralMesh : reads
writeVtu ..> "*" VtuField : reads
writeVtu ..> VtuEncoding
writeVtu ..> InvalidArgumentError : throws
writeVtu ..> FileError : throws
VtuField --> FieldLocation
@enduml
