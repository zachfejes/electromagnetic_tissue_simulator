#pragma once

/// @file
/// @brief An immutable, validated tetrahedral mesh.

#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ets {

/// @brief An immutable first-order tetrahedral mesh with named regions (D-62, D-70).
///
/// Every instance satisfies the mesh invariants: the constructor checks them in
/// this order and throws `MeshValidationError` for the first one that fails, with
/// the `MeshValidationError::Reason` shown (D-71, D-76, D-77):
///
/// 1. the mesh has at least one tetrahedron (`NoTetrahedra`);
/// 2. every node index is less than the node count (`NodeIndexOutOfRange`);
/// 3. every region index is less than the region count (`RegionIndexOutOfRange`);
/// 4. every tetrahedron is in a `RegionKind::Volume` region and every triangle in a
///    `RegionKind::Surface` region (`RegionKindMismatch`);
/// 5. region names are non-empty (`EmptyRegionName`);
/// 6. region names are valid UTF-8 (`InvalidUtf8RegionName`, D-100);
/// 7. region names contain no control characters, U+0000 to U+001F and U+007F to
///    U+009F (`ControlCharacterInRegionName`, D-100);
/// 8. region names are unique across volumes and surfaces (`DuplicateRegionName`,
///    reported on the second occurrence);
/// 9. every region contains at least one element (`EmptyRegion`);
/// 10. every coordinate is finite (`NonFiniteCoordinate`);
/// 11. every node is used by at least one tetrahedron (`UnusedNode`);
/// 12. every triangle has the same three nodes as a face of some tetrahedron
///     (`TriangleNotOnTetrahedronFace`);
/// 13. no tetrahedron is inverted (`InvertedTetrahedron`, D-78);
/// 14. every tetrahedron has shape quality at least @f$10^{-8}@f$
///     (`DegenerateTetrahedron`, D-68).
///
/// Index checks come first so later checks never read out of range. Every message
/// starts with the item and its index, for example `tetrahedron 3: …`, or `mesh: …`.
///
/// Two of the checks are geometric. For a tetrahedron with corners
/// @f$\mathbf{a}, \mathbf{b}, \mathbf{c}, \mathbf{d}@f$, the signed volume is
/// @f[ V = \tfrac{1}{6}\,(\mathbf{b} - \mathbf{a}) \cdot
///        \big( (\mathbf{c} - \mathbf{a}) \times (\mathbf{d} - \mathbf{a}) \big). @f]
/// A negative @f$V@f$ means the element is inverted (D-78). The shape quality is
/// @f[ q = \frac{V}{L_\mathrm{rms}^3}, \qquad
///     L_\mathrm{rms} = \sqrt{\tfrac{1}{6} \textstyle\sum_{\text{6 edges}} \ell_i^2}, @f]
/// which does not depend on the element's size: a regular tetrahedron has
/// @f$q = 1/(6\sqrt{2}) \approx 0.118@f$ and a flat one @f$q = 0@f$. Element
/// matrices in the finite element method grow roughly as @f$1/q@f$, so elements
/// with @f$q < 10^{-8}@f$ would cost about half of a double's 16 significant digits
/// and are rejected as degenerate (D-68).
class TetrahedralMesh {
public:
  /// @brief Builds a mesh after checking every invariant.
  /// @param nodes Node positions, in metres.
  /// @param tetrahedra Volume elements.
  /// @param boundaryTriangles Surface elements: faces of tetrahedra on boundaries or interfaces.
  /// @param regions Named volume and surface regions referred to by the elements.
  /// @throws MeshValidationError if any invariant fails.
  TetrahedralMesh(std::vector<Vector3> nodes, std::vector<Tetrahedron> tetrahedra,
                  std::vector<Triangle> boundaryTriangles, std::vector<Region> regions);

  /// @return Node positions, in metres, indexed by `NodeIndex`.
  [[nodiscard]] std::span<const Vector3> nodes() const noexcept;
  /// @return The volume elements.
  [[nodiscard]] std::span<const Tetrahedron> tetrahedra() const noexcept;
  /// @return The surface elements.
  [[nodiscard]] std::span<const Triangle> boundaryTriangles() const noexcept;
  /// @return The regions, indexed by `RegionIndex`.
  [[nodiscard]] std::span<const Region> regions() const noexcept;

  /// @brief Finds a region by its exact, case-sensitive name.
  /// @param name The region name.
  /// @return The region's index, or no value if no region has that name.
  [[nodiscard]] std::optional<RegionIndex> findRegion(std::string_view name) const;

private:
  std::vector<Vector3> nodes_;
  std::vector<Tetrahedron> tetrahedra_;
  std::vector<Triangle> boundaryTriangles_;
  std::vector<Region> regions_;
};

} // namespace ets
