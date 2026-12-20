#include "ConnectedGroups.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"

#include <cstddef>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ets::detail {

namespace {

// Disjoint sets of nodes (union-find with path halving, which keeps the amortised cost of each
// operation logarithmic in the number of nodes).
class NodeGroups {
public:
  explicit NodeGroups(std::size_t nodes) : parent_(nodes) {
    std::iota(parent_.begin(), parent_.end(), NodeIndex{0});
  }

  // The representative node of the group holding `node`.
  NodeIndex root(NodeIndex node) {
    while (parent_[node] != node) {
      parent_[node] = parent_[parent_[node]];
      node = parent_[node];
    }
    return node;
  }

  // Puts the groups of `a` and `b` together.
  void join(NodeIndex a, NodeIndex b) { parent_[root(b)] = root(a); }

private:
  std::vector<NodeIndex> parent_;
};

} // namespace

void requireFixedNodeInEveryGroup(const TetrahedralMesh &mesh,
                                  std::span<const std::optional<double>> fixed) {
  NodeGroups groups(mesh.nodes().size());
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    for (std::size_t corner = 1; corner < 4; ++corner) {
      groups.join(tetrahedron.nodes[0], tetrahedron.nodes.at(corner));
    }
  }
  std::vector<bool> groupHasFixedNode(mesh.nodes().size(), false);
  for (std::size_t node = 0; node < fixed.size(); ++node) {
    if (fixed[node].has_value()) {
      groupHasFixedNode[groups.root(static_cast<NodeIndex>(node))] = true;
    }
  }
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    const NodeIndex group = groups.root(tetrahedron.nodes[0]);
    if (groupHasFixedNode[group]) {
      continue;
    }
    std::vector<bool> inGroup(mesh.regions().size(), false);
    for (const Tetrahedron &other : mesh.tetrahedra()) {
      if (groups.root(other.nodes[0]) == group) {
        inGroup[other.region] = true;
      }
    }
    std::string names;
    for (std::size_t region = 0; region < inGroup.size(); ++region) {
      if (inGroup[region]) {
        names += (names.empty() ? "\"" : ", \"") + mesh.regions()[region].name + "\"";
      }
    }
    throw InvalidArgumentError("solveElectrostatics: the connected group of volume regions " +
                               names +
                               " touches no fixed-potential surface, so its potential is "
                               "undetermined (D-140)");
  }
}

} // namespace ets::detail
