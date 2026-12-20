#include "ReducedSystem.hpp"

#include "LinearTetrahedron.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/physics/Tensor3.hpp"

#include <Eigen/SparseCore>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ets::detail {

namespace {

// Marks a node with no unknown in the node-to-unknown map.
constexpr Eigen::Index FIXED = -1;

} // namespace

ReducedSystem assembleReducedSystem(const TetrahedralMesh &mesh,
                                    std::span<const Tensor3> coefficients,
                                    std::span<const std::optional<double>> fixed) {
  ReducedSystem system;
  std::vector<Eigen::Index> unknownOf(fixed.size(), FIXED);
  std::vector<double> fixedValue(fixed.size(), 0.0); // u_c; unused for a free node.
  for (std::size_t node = 0; node < fixed.size(); ++node) {
    const std::optional<double> &value = fixed[node];
    if (value.has_value()) {
      fixedValue[node] = *value;
    } else {
      unknownOf[node] = static_cast<Eigen::Index>(system.freeNodes.size());
      system.freeNodes.push_back(static_cast<NodeIndex>(node));
    }
  }
  const auto unknowns = static_cast<Eigen::Index>(system.freeNodes.size());
  system.rightHandSide = Eigen::VectorXd::Zero(unknowns);

  std::vector<Eigen::Triplet<double>> entries;
  entries.reserve(16 * mesh.tetrahedra().size());
  for (std::size_t element = 0; element < mesh.tetrahedra().size(); ++element) {
    const std::array<NodeIndex, 4> &nodes = mesh.tetrahedra()[element].nodes;
    std::array<Vector3, 4> corners{};
    for (std::size_t corner = 0; corner < 4; ++corner) {
      corners.at(corner) = mesh.nodes()[nodes.at(corner)];
    }
    const ElementMatrix local = stiffnessMatrix(linearTetrahedron(corners), coefficients[element]);
    for (std::size_t i = 0; i < 4; ++i) {
      const Eigen::Index row = unknownOf[nodes.at(i)];
      if (row == FIXED) {
        continue;
      }
      for (std::size_t j = 0; j < 4; ++j) {
        const NodeIndex node = nodes.at(j);
        const Eigen::Index column = unknownOf[node];
        if (column == FIXED) {
          system.rightHandSide[row] -= local.at(i).at(j) * fixedValue[node];
        } else {
          entries.emplace_back(row, column, local.at(i).at(j));
        }
      }
    }
  }
  system.matrix.resize(unknowns, unknowns);
  system.matrix.setFromTriplets(entries.begin(), entries.end());
  return system;
}

} // namespace ets::detail
