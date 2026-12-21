#include "FixedNodePotentials.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <format>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ets::detail {

std::vector<std::optional<double>>
fixedNodePotentials(const TetrahedralMesh &mesh,
                    const std::map<std::string, SurfaceCondition> &conditions) {
  std::vector<std::optional<double>> potentials(mesh.nodes().size());
  std::vector<RegionIndex> fixedBy(mesh.nodes().size()); // The surface that fixed each node.
  for (const Triangle &triangle : mesh.boundaryTriangles()) {
    const std::string &surface = mesh.regions()[triangle.region].name;
    const auto *fixedPotential = std::get_if<FixedPotential>(&conditions.at(surface));
    if (fixedPotential == nullptr) {
      continue; // A Natural surface imposes nothing.
    }
    const double voltage = fixedPotential->voltage;
    for (const NodeIndex node : triangle.nodes) {
      std::optional<double> &potential = potentials[node];
      if (potential.has_value() && *potential != voltage) {
        const Vector3 &position = mesh.nodes()[node];
        throw InvalidArgumentError(std::format(
            "solveElectrostatics: node {} at ({}, {}, {}) m is on surfaces \"{}\" ({} V) and "
            "\"{}\" ({} V), which fix different potentials",
            node, position.x, position.y, position.z, mesh.regions()[fixedBy[node]].name,
            *potential, surface, voltage));
      }
      potential = voltage;
      fixedBy[node] = triangle.region;
    }
  }
  return potentials;
}

} // namespace ets::detail
