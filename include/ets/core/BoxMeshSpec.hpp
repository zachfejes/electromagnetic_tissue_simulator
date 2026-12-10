#pragma once

/// @file
/// @brief Specification of a box mesh made of flat layers.

#include "ets/core/Vector3.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ets {

/// @brief A coordinate axis.
enum class Axis : std::uint8_t {
  X, ///< The x axis.
  Y, ///< The y axis.
  Z, ///< The z axis.
};

/// @brief One flat layer of a generated box (D-79).
struct BoxLayer {
  std::string name;    ///< Name of the layer's volume region; non-empty, valid UTF-8 with no
                       ///< control characters, unique, and not a face name (`xmin` … `zmax`).
  double thickness;    ///< Thickness along the layer axis, in metres; positive and finite.
  std::uint32_t cells; ///< Number of cells across the layer; at least 1.
};

/// @brief A rigid transform applied to a generated box: a rotation about the
/// origin followed by a translation (D-81).
///
/// Each node position @f$\mathbf{p}@f$ becomes @f$\mathbf{p}' = R\,\mathbf{p} + \mathbf{t}@f$,
/// where @f$R@f$ rotates by `rotationAngle` about the unit vector
/// @f$\hat{\mathbf{k}}@f$ along `rotationAxis` (Rodrigues' rotation formula):
/// @f[ R\,\mathbf{p} = \mathbf{p}\cos\theta + (\hat{\mathbf{k}} \times \mathbf{p})\sin\theta
///     + \hat{\mathbf{k}}\,(\hat{\mathbf{k}} \cdot \mathbf{p})(1 - \cos\theta). @f]
/// A positive angle turns by the right-hand rule about the axis. Face names
/// (`xmin` …) refer to the faces before the transform.
struct BoxTransform {
  Vector3 rotationAxis; ///< Rotation axis; any non-zero, finite length.
  double rotationAngle; ///< Rotation angle @f$\theta@f$, in radians; finite.
  Vector3 translation;  ///< Translation @f$\mathbf{t}@f$ applied after the rotation, in metres;
                        ///< finite.
};

/// @brief Random displacement of a generated box's interior nodes (D-69, D-82).
///
/// Before any transform is applied, each interior node moves by a random vector
/// of length at most `fraction` times the smallest cell edge of the box. Nodes on
/// the outer faces don't move, and nodes on an interface between layers move only
/// within that interface, so faces and material boundaries stay flat. With
/// `fraction` at most 0.2 no element can invert: the smallest corner-to-face height
/// of the cube-split tetrahedra is about 0.707 of a cell edge. The same `seed`
/// always gives the same mesh, on every platform.
struct BoxPerturbation {
  double fraction;    ///< Largest displacement, as a fraction of the smallest cell edge; 0 to 0.2.
  std::uint64_t seed; ///< Seed for the random sequence.
};

/// @brief Specification of a tetrahedral box mesh made of flat layers (FR-14).
///
/// The box starts at `minCorner`. Its layers are stacked along `layerAxis`, so its
/// extent along that axis is the sum of the layer thicknesses. Along the other
/// two axes, taken in x, y, z order (for `layerAxis = Axis::Z`: x then y), it has
/// one size and one cell count each.
///
/// `generateBoxMesh` throws `InvalidArgumentError` naming the field, for example
/// `BoxMeshSpec.layers[1].thickness`, if:
/// - `layerAxis` is not one of the three axes, or `minCorner` has a non-finite coordinate;
/// - `layers` is empty;
/// - a layer name is empty, is not valid UTF-8, contains a control character (D-100),
///   is a face name (`xmin` … `zmax`) or repeats an earlier layer's name;
/// - a thickness or cross-section size is not positive and finite, or a cell count is 0;
/// - the transform's axis is zero or not finite, or its angle or translation is not finite;
/// - the perturbation fraction is not between 0 and 0.2;
/// - the grid would have more than @f$2^{32}@f$ nodes, too many for 32-bit `NodeIndex`.
struct BoxMeshSpec {
  Vector3 minCorner;                              ///< Minimum corner, in metres; finite.
  Axis layerAxis;                                 ///< Axis the layers are stacked along.
  std::vector<BoxLayer> layers;                   ///< At least one layer, from `minCorner` upwards.
  std::array<double, 2> crossSectionSize;         ///< Sizes along the other two axes, in metres;
                                                  ///< positive and finite.
  std::array<std::uint32_t, 2> crossSectionCells; ///< Cell counts along the other two axes; at
                                                  ///< least 1.
  std::optional<BoxTransform> transform;          ///< Optional rotation and translation (D-81).
  std::optional<BoxPerturbation> perturbation;    ///< Optional random node displacement (D-82).
};

} // namespace ets
