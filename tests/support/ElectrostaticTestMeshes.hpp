#pragma once

// Test-only meshes, materials and geometry shared by the solver tests.

#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Material.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/physics/Tensor3.hpp"

#include <array>
#include <string>
#include <vector>

namespace ets::test {

/// A static operating point at room temperature.
inline const OperatingPoint STATIC_POINT{.frequency = 0.0, .temperature = 293.15};

/// The mesh made by `spec` with only the faces in `faces` (of xmin … zmax) kept as surface
/// regions. The other faces are dropped, so nothing is imposed on them (D-63) and they act as
/// natural boundaries, D · n = 0.
TetrahedralMesh boxWithFaces(const BoxMeshSpec &spec, const std::vector<std::string> &faces);

/// The mesh made by `spec` with only its zmin and zmax faces kept: plates on the box's bottom and
/// top, with natural side faces.
TetrahedralMesh plateMesh(const BoxMeshSpec &spec);

/// A 3 × 3 matrix, row by row.
using Matrix3 = std::array<std::array<double, 3>, 3>;

/// The rotation by `angle` (rad) about the unit vector `k`, by Rodrigues' formula
/// R = I + sin θ [k]× + (1 − cos θ) [k]×², written out entry by entry.
Matrix3 rotation(const Vector3 &k, double angle);

/// R diag(d) Rᵀ: a symmetric tensor whose principal axes are the columns of R, with principal
/// values d.
Tensor3 rotatedDiagonal(const Matrix3 &r, const std::array<double, 3> &d);

/// The rotation axis used by the tilted meshes: (1, 2, 2) / 3, a unit vector.
constexpr Vector3 TILT_AXIS{1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0};
/// The rotation angle used by the tilted meshes, in rad: not a multiple of π/2, so no edge of the
/// box stays parallel to a coordinate axis.
constexpr double TILT_ANGLE = 0.7;
/// The translation applied to the tilted meshes after the rotation, in m.
constexpr Vector3 TILT_SHIFT{0.02, -0.01, 0.005};

/// A material with relative permittivity `permittivity`; σ and μᵣ play no part in
/// electrostatics.
Material dielectric(const std::string &name, const Tensor3 &permittivity);

/// A 3 mm slab with a 4 mm × 5 mm cross-section, 4 × 3 × 3 cells, filled with region "slab",
/// rotated by TILT_ANGLE about TILT_AXIS, shifted by TILT_SHIFT and with its interior nodes
/// perturbed (seed 5), with all six faces kept as surface regions xmin … zmax.
TetrahedralMesh tiltedBox();

/// `mesh` with its surface region `surface` replaced by two: `left`, the triangles whose centroid
/// has x below `x` (m), and `right`, the others. They share the nodes along the dividing line.
TetrahedralMesh withSplitSurface(const TetrahedralMesh &mesh, const std::string &surface, double x,
                                 const std::string &left, const std::string &right);

/// `mesh` with every node rotated by `r` about the origin.
TetrahedralMesh rotatedMesh(const TetrahedralMesh &mesh, const Matrix3 &r);

} // namespace ets::test
