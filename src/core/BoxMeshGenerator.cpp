#include "ets/core/BoxMeshGenerator.hpp"

#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ets {

namespace {

constexpr std::size_t AXIS_COUNT = 3;

// Face region names, in region order (D-85).
constexpr std::array<const char *, 6> FACE_NAMES{"xmin", "xmax", "ymin", "ymax", "zmin", "zmax"};

// The grid's plane coordinates along each axis, and, along the layer axis, the
// layer that each cell belongs to.
struct Grid {
  std::array<std::vector<double>, AXIS_COUNT> planes;
  std::vector<RegionIndex> cellLayer;
  std::size_t layerAxis = 0;
};

// The two axes other than the layer axis, in increasing order.
std::array<std::size_t, 2> crossAxes(std::size_t layerAxis) {
  if (layerAxis == 0) {
    return {1, 2};
  }
  if (layerAxis == 1) {
    return {0, 2};
  }
  return {0, 1};
}

double component(const Vector3 &point, std::size_t axis) {
  const std::array<double, AXIS_COUNT> components{point.x, point.y, point.z};
  return components.at(axis);
}

Grid buildGrid(const BoxMeshSpec &spec) {
  Grid grid;
  grid.layerAxis = static_cast<std::size_t>(spec.layerAxis);

  std::vector<double> &layerPlanes = grid.planes.at(grid.layerAxis);
  double layerStart = component(spec.minCorner, grid.layerAxis);
  layerPlanes.push_back(layerStart);
  for (std::size_t layer = 0; layer < spec.layers.size(); ++layer) {
    const BoxLayer &boxLayer = spec.layers[layer];
    for (std::uint32_t cell = 1; cell <= boxLayer.cells; ++cell) {
      layerPlanes.push_back(layerStart + (boxLayer.thickness * cell / boxLayer.cells));
      grid.cellLayer.push_back(static_cast<RegionIndex>(layer));
    }
    layerStart = layerPlanes.back();
  }

  const std::array<std::size_t, 2> others = crossAxes(grid.layerAxis);
  for (std::size_t side = 0; side < others.size(); ++side) {
    const std::size_t axis = others.at(side);
    const double start = component(spec.minCorner, axis);
    const std::uint32_t cells = spec.crossSectionCells.at(side);
    std::vector<double> &planes = grid.planes.at(axis);
    for (std::uint32_t plane = 0; plane <= cells; ++plane) {
      planes.push_back(start + (spec.crossSectionSize.at(side) * plane / cells));
    }
  }
  return grid;
}

// Node numbering: x fastest, then y, then z.
class NodeNumbering {
public:
  explicit NodeNumbering(const Grid &grid)
      : sizeX_(grid.planes[0].size()), sizeY_(grid.planes[1].size()) {}

  [[nodiscard]] NodeIndex at(std::size_t i, std::size_t j, std::size_t k) const {
    return static_cast<NodeIndex>(i + (sizeX_ * (j + (sizeY_ * k))));
  }

private:
  std::size_t sizeX_;
  std::size_t sizeY_;
};

std::vector<Vector3> buildNodes(const Grid &grid) {
  std::vector<Vector3> nodes;
  nodes.reserve(grid.planes[0].size() * grid.planes[1].size() * grid.planes[2].size());
  for (const double z : grid.planes[2]) {
    for (const double y : grid.planes[1]) {
      for (const double x : grid.planes[0]) {
        nodes.push_back({x, y, z});
      }
    }
  }
  return nodes;
}

// The 6 axis orders of the Kuhn decomposition and whether each is an even
// permutation. A path from the cell's (0,0,0) corner to its (1,1,1) corner,
// stepping along the axes in one of these orders, visits the 4 corners of one
// tetrahedron. Even permutations give positive orientation (D-78); odd ones are
// made positive by swapping the last two corners.
struct KuhnPath {
  std::array<std::size_t, AXIS_COUNT> order;
  bool even;
};

constexpr std::array<KuhnPath, 6> KUHN_PATHS{{{{0, 1, 2}, true},
                                              {{1, 2, 0}, true},
                                              {{2, 0, 1}, true},
                                              {{0, 2, 1}, false},
                                              {{2, 1, 0}, false},
                                              {{1, 0, 2}, false}}};

std::vector<Tetrahedron> buildTetrahedra(const Grid &grid, const NodeNumbering &numbering) {
  const std::array<std::size_t, AXIS_COUNT> cells{
      grid.planes[0].size() - 1, grid.planes[1].size() - 1, grid.planes[2].size() - 1};
  std::vector<Tetrahedron> tetrahedra;
  tetrahedra.reserve(6 * cells[0] * cells[1] * cells[2]);
  for (std::size_t k = 0; k < cells[2]; ++k) {
    for (std::size_t j = 0; j < cells[1]; ++j) {
      for (std::size_t i = 0; i < cells[0]; ++i) {
        const std::array<std::size_t, AXIS_COUNT> cell{i, j, k};
        const RegionIndex region = grid.cellLayer.at(cell.at(grid.layerAxis));
        for (const KuhnPath &path : KUHN_PATHS) {
          std::array<std::size_t, AXIS_COUNT> corner = cell;
          std::array<NodeIndex, 4> nodes{};
          nodes[0] = numbering.at(corner[0], corner[1], corner[2]);
          for (std::size_t step = 0; step < AXIS_COUNT; ++step) {
            ++corner.at(path.order.at(step));
            nodes.at(step + 1) = numbering.at(corner[0], corner[1], corner[2]);
          }
          if (!path.even) {
            std::swap(nodes[2], nodes[3]);
          }
          tetrahedra.push_back({.nodes = nodes, .region = region});
        }
      }
    }
  }
  return tetrahedra;
}

// Each outer face cell is split along the diagonal from its lowest to its
// highest corner, which is the diagonal the Kuhn tetrahedra use (D-85).
std::vector<Triangle> buildFaceTriangles(const Grid &grid, const NodeNumbering &numbering,
                                         RegionIndex firstFaceRegion) {
  std::vector<Triangle> triangles;
  for (std::size_t axis = 0; axis < AXIS_COUNT; ++axis) {
    const std::array<std::size_t, 2> others = crossAxes(axis);
    const std::size_t firstCells = grid.planes.at(others[0]).size() - 1;
    const std::size_t secondCells = grid.planes.at(others[1]).size() - 1;
    for (std::size_t side = 0; side < 2; ++side) {
      const RegionIndex region = firstFaceRegion + static_cast<RegionIndex>((2 * axis) + side);
      const std::size_t plane = (side == 0) ? 0 : grid.planes.at(axis).size() - 1;
      const auto node = [&](std::size_t first, std::size_t second) {
        std::array<std::size_t, AXIS_COUNT> index{};
        index.at(axis) = plane;
        index.at(others[0]) = first;
        index.at(others[1]) = second;
        return numbering.at(index[0], index[1], index[2]);
      };
      for (std::size_t second = 0; second < secondCells; ++second) {
        for (std::size_t first = 0; first < firstCells; ++first) {
          const NodeIndex low = node(first, second);
          const NodeIndex high = node(first + 1, second + 1);
          triangles.push_back({.nodes = {low, node(first + 1, second), high}, .region = region});
          triangles.push_back({.nodes = {low, high, node(first, second + 1)}, .region = region});
        }
      }
    }
  }
  return triangles;
}

std::vector<Region> buildRegions(const BoxMeshSpec &spec) {
  std::vector<Region> regions;
  regions.reserve(spec.layers.size() + FACE_NAMES.size());
  for (const BoxLayer &layer : spec.layers) {
    regions.push_back({.name = layer.name, .kind = RegionKind::Volume, .gmshTag = {}});
  }
  for (const char *face : FACE_NAMES) {
    regions.push_back({.name = face, .kind = RegionKind::Surface, .gmshTag = {}});
  }
  return regions;
}

[[noreturn]] void rejectField(const std::string &field, const std::string &problem) {
  throw InvalidArgumentError("BoxMeshSpec." + field + ": " + problem);
}

void requirePositiveFinite(double value, const std::string &field) {
  if (!std::isfinite(value) || value <= 0.0) {
    rejectField(field, "must be a positive, finite length in metres");
  }
}

void requireCells(std::uint32_t cells, const std::string &field) {
  if (cells == 0) {
    rejectField(field, "must be at least 1");
  }
}

void validateLayers(const std::vector<BoxLayer> &layers) {
  if (layers.empty()) {
    rejectField("layers", "must contain at least one layer");
  }
  std::set<std::string_view> names;
  for (std::size_t index = 0; index < layers.size(); ++index) {
    const BoxLayer &layer = layers[index];
    const std::string field = "layers[" + std::to_string(index) + "]";
    if (layer.name.empty()) {
      rejectField(field + ".name", "must not be empty");
    }
    if (std::ranges::find(FACE_NAMES, std::string_view(layer.name)) != FACE_NAMES.end()) {
      rejectField(field + ".name", "\"" + layer.name + "\" is reserved for a face of the box");
    }
    if (!names.insert(layer.name).second) {
      rejectField(field + ".name", "\"" + layer.name + "\" is already used by another layer");
    }
    requirePositiveFinite(layer.thickness, field + ".thickness");
    requireCells(layer.cells, field + ".cells");
  }
}

void validateSpec(const BoxMeshSpec &spec) {
  if (static_cast<std::size_t>(spec.layerAxis) >= AXIS_COUNT) {
    rejectField("layerAxis", "must be Axis::X, Axis::Y or Axis::Z");
  }
  if (!std::isfinite(spec.minCorner.x) || !std::isfinite(spec.minCorner.y) ||
      !std::isfinite(spec.minCorner.z)) {
    rejectField("minCorner", "must have finite coordinates");
  }
  validateLayers(spec.layers);
  for (std::size_t side = 0; side < 2; ++side) {
    requirePositiveFinite(spec.crossSectionSize.at(side),
                          "crossSectionSize[" + std::to_string(side) + "]");
    requireCells(spec.crossSectionCells.at(side),
                 "crossSectionCells[" + std::to_string(side) + "]");
  }
  std::uint64_t layerCells = 0;
  for (const BoxLayer &layer : spec.layers) {
    layerCells += layer.cells;
  }
  const std::uint64_t nodeCount = (layerCells + 1) *
                                  (spec.crossSectionCells[0] + std::uint64_t{1}) *
                                  (spec.crossSectionCells[1] + std::uint64_t{1});
  if (nodeCount > std::uint64_t{std::numeric_limits<NodeIndex>::max()} + 1) {
    rejectField("layers and crossSectionCells",
                "give too many nodes (" + std::to_string(nodeCount) + ") for 32-bit node indices");
  }
}

} // namespace

TetrahedralMesh generateBoxMesh(const BoxMeshSpec &spec) {
  validateSpec(spec);
  const Grid grid = buildGrid(spec);
  const NodeNumbering numbering(grid);
  return {buildNodes(grid), buildTetrahedra(grid, numbering),
          buildFaceTriangles(grid, numbering, static_cast<RegionIndex>(spec.layers.size())),
          buildRegions(spec)};
}

} // namespace ets
