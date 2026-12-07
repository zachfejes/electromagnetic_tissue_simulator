#include "ets/core/TetrahedralMesh.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/MeshValidationError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ets {

namespace {

using Reason = MeshValidationError::Reason;
using Item = MeshValidationError::Item;

std::string itemLabel(Item item, std::size_t index) {
  if (item == Item::Mesh) {
    return "mesh";
  }
  constexpr std::array<std::string_view, 5> ITEM_NAMES{"mesh", "node", "tetrahedron", "triangle",
                                                       "region"};
  return std::string(ITEM_NAMES.at(static_cast<std::size_t>(item))) + " " + std::to_string(index);
}

[[noreturn]] void reject(Reason reason, Item item, std::size_t index, const std::string &detail) {
  throw MeshValidationError(reason, item, index, itemLabel(item, index) + ": " + detail);
}

// Check 2 for one kind of element.
template <typename Element>
void checkNodeIndices(std::span<const Element> elements, Item item, std::size_t nodeCount) {
  for (std::size_t index = 0; index < elements.size(); ++index) {
    for (const NodeIndex node : elements[index].nodes) {
      if (node >= nodeCount) {
        reject(Reason::NodeIndexOutOfRange, item, index,
               "node index " + std::to_string(node) + " is out of range (" +
                   std::to_string(nodeCount) + " nodes)");
      }
    }
  }
}

// Check 3 for one kind of element.
template <typename Element>
void checkRegionIndices(std::span<const Element> elements, Item item, std::size_t regionCount) {
  for (std::size_t index = 0; index < elements.size(); ++index) {
    if (elements[index].region >= regionCount) {
      reject(Reason::RegionIndexOutOfRange, item, index,
             "region index " + std::to_string(elements[index].region) + " is out of range (" +
                 std::to_string(regionCount) + " regions)");
    }
  }
}

// Check 4 for one kind of element.
template <typename Element>
void checkRegionKinds(std::span<const Element> elements, Item item, std::span<const Region> regions,
                      RegionKind requiredKind, std::string_view wrongKindName) {
  for (std::size_t index = 0; index < elements.size(); ++index) {
    const Region &region = regions[elements[index].region];
    if (region.kind != requiredKind) {
      reject(Reason::RegionKindMismatch, item, index,
             "belongs to region \"" + region.name + "\", which is a " + std::string(wrongKindName) +
                 " region");
    }
  }
}

// The range of bytes allowed at a position within a UTF-8 sequence.
struct ByteRange {
  unsigned low;
  unsigned high;
};

// The range allowed for the continuation byte at `index` (1 to 3) of a sequence
// with this lead byte. The second byte of some sequences has a narrower range,
// which rules out overlong forms, surrogates (U+D800 to U+DFFF) and code points
// above U+10FFFF (table 3-7 of the Unicode standard).
ByteRange continuationRange(unsigned char lead, std::size_t index) {
  if (index == 1) {
    if (lead == 0xE0) {
      return {.low = 0xA0, .high = 0xBF};
    }
    if (lead == 0xED) {
      return {.low = 0x80, .high = 0x9F};
    }
    if (lead == 0xF0) {
      return {.low = 0x90, .high = 0xBF};
    }
    if (lead == 0xF4) {
      return {.low = 0x80, .high = 0x8F};
    }
  }
  return {.low = 0x80, .high = 0xBF};
}

// Whether the name has a byte in the range at the offset.
bool hasByteInRange(std::string_view name, std::size_t offset, ByteRange range) {
  if (offset >= name.size()) {
    return false;
  }
  const auto byte = static_cast<unsigned char>(name[offset]);
  return byte >= range.low && byte <= range.high;
}

// The length of the UTF-8 sequence that starts with the lead byte, or 0 if no
// sequence starts with it.
std::size_t sequenceLength(unsigned char lead) {
  if (lead < 0x80) {
    return 1;
  }
  if (lead >= 0xC2 && lead <= 0xDF) {
    return 2;
  }
  if (lead >= 0xE0 && lead <= 0xEF) {
    return 3;
  }
  if (lead >= 0xF0 && lead <= 0xF4) {
    return 4;
  }
  return 0;
}

// The length of the valid UTF-8 sequence at the offset, or 0 if the bytes
// there aren't valid UTF-8.
std::size_t validSequenceLength(std::string_view name, std::size_t offset) {
  const auto lead = static_cast<unsigned char>(name[offset]);
  const std::size_t length = sequenceLength(lead);
  for (std::size_t index = 1; index < length; ++index) {
    if (!hasByteInRange(name, offset + index, continuationRange(lead, index))) {
      return 0;
    }
  }
  return length;
}

// The byte offset of the first sequence in the name that isn't valid UTF-8.
std::optional<std::size_t> findInvalidUtf8(std::string_view name) {
  for (std::size_t offset = 0; offset < name.size();) {
    const std::size_t length = validSequenceLength(name, offset);
    if (length == 0) {
      return offset;
    }
    offset += length;
  }
  return std::nullopt;
}

// The code point of the valid UTF-8 sequence at the offset if it is a control
// character (U+0000 to U+001F, U+007F to U+009F). UTF-8 encodes U+0080 to
// U+009F as 0xC2 followed by 0x80 to 0x9F, so no code point needs decoding in
// full.
std::optional<unsigned> controlCodePointAt(std::string_view name, std::size_t offset) {
  const auto lead = static_cast<unsigned char>(name[offset]);
  if (lead < 0x20 || lead == 0x7F) {
    return lead;
  }
  if (lead == 0xC2) {
    const auto second = static_cast<unsigned char>(name[offset + 1]);
    if (second <= 0x9F) {
      return second;
    }
  }
  return std::nullopt;
}

// A control character in a name: its byte offset and code point.
struct ControlCharacter {
  std::size_t offset;
  unsigned codePoint;
};

// The first control character in a name that is valid UTF-8.
std::optional<ControlCharacter> findControlCharacter(std::string_view name) {
  for (std::size_t offset = 0; offset < name.size();) {
    if (const std::optional<unsigned> codePoint = controlCodePointAt(name, offset)) {
      return ControlCharacter{.offset = offset, .codePoint = *codePoint};
    }
    offset += validSequenceLength(name, offset);
  }
  return std::nullopt;
}

// The name with each control character and each byte that isn't part of a
// valid UTF-8 sequence written as \xNN, for quoting in a message.
std::string escapedName(std::string_view name) {
  std::string escaped;
  for (std::size_t offset = 0; offset < name.size();) {
    const std::size_t validLength = validSequenceLength(name, offset);
    const std::size_t length = (validLength == 0) ? 1 : validLength;
    const std::string_view bytes = name.substr(offset, length);
    if (validLength != 0 && !controlCodePointAt(name, offset).has_value()) {
      escaped += bytes;
    } else {
      for (const char byte : bytes) {
        escaped += std::format("\\x{:02X}", static_cast<unsigned char>(byte));
      }
    }
    offset += length;
  }
  return escaped;
}

// Checks 5 and 6.
void checkRegionNames(std::span<const Region> regions) {
  for (std::size_t index = 0; index < regions.size(); ++index) {
    if (regions[index].name.empty()) {
      reject(Reason::EmptyRegionName, Item::Region, index, "has an empty name");
    }
  }
  for (std::size_t index = 0; index < regions.size(); ++index) {
    const std::string &name = regions[index].name;
    if (const std::optional<std::size_t> offset = findInvalidUtf8(name)) {
      reject(Reason::InvalidUtf8RegionName, Item::Region, index,
             "name \"" + escapedName(name) + "\" is not valid UTF-8 at byte " +
                 std::to_string(*offset));
    }
  }
  for (std::size_t index = 0; index < regions.size(); ++index) {
    const std::string &name = regions[index].name;
    if (const std::optional<ControlCharacter> control = findControlCharacter(name)) {
      reject(Reason::ControlCharacterInRegionName, Item::Region, index,
             std::format("name \"{}\" contains control character U+{:04X} at byte {}",
                         escapedName(name), control->codePoint, control->offset));
    }
  }
  std::unordered_set<std::string_view> seenNames;
  for (std::size_t index = 0; index < regions.size(); ++index) {
    if (!seenNames.insert(regions[index].name).second) {
      reject(Reason::DuplicateRegionName, Item::Region, index,
             "name \"" + regions[index].name + "\" is already used by another region");
    }
  }
}

// Check 7.
void checkRegionsNotEmpty(std::span<const Region> regions, std::span<const Tetrahedron> tetrahedra,
                          std::span<const Triangle> triangles) {
  std::vector<bool> used(regions.size(), false);
  for (const Tetrahedron &tetrahedron : tetrahedra) {
    used[tetrahedron.region] = true;
  }
  for (const Triangle &triangle : triangles) {
    used[triangle.region] = true;
  }
  for (std::size_t index = 0; index < regions.size(); ++index) {
    if (!used[index]) {
      reject(Reason::EmptyRegion, Item::Region, index,
             "region \"" + regions[index].name + "\" contains no elements");
    }
  }
}

// Check 8.
void checkCoordinatesFinite(std::span<const Vector3> nodes) {
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    const Vector3 &node = nodes[index];
    if (!std::isfinite(node.x) || !std::isfinite(node.y) || !std::isfinite(node.z)) {
      reject(Reason::NonFiniteCoordinate, Item::Node, index, "has a NaN or infinite coordinate");
    }
  }
}

// For each node, the tetrahedra that use it, in compressed form: the
// tetrahedra of node n are tetrahedra[offsets[n] .. offsets[n + 1]).
struct NodeTetrahedra {
  std::vector<std::size_t> offsets;
  std::vector<std::size_t> tetrahedra;
};

NodeTetrahedra buildNodeTetrahedra(std::size_t nodeCount, std::span<const Tetrahedron> tetrahedra) {
  NodeTetrahedra result{.offsets = std::vector<std::size_t>(nodeCount + 1, 0), .tetrahedra = {}};
  for (const Tetrahedron &tetrahedron : tetrahedra) {
    for (const NodeIndex node : tetrahedron.nodes) {
      ++result.offsets[node + 1];
    }
  }
  for (std::size_t node = 0; node < nodeCount; ++node) {
    result.offsets[node + 1] += result.offsets[node];
  }
  result.tetrahedra.resize(result.offsets[nodeCount]);
  std::vector<std::size_t> next(result.offsets.begin(), result.offsets.end() - 1);
  for (std::size_t index = 0; index < tetrahedra.size(); ++index) {
    for (const NodeIndex node : tetrahedra[index].nodes) {
      result.tetrahedra[next[node]++] = index;
    }
  }
  return result;
}

// Check 9.
void checkNodesUsed(const NodeTetrahedra &nodeTetrahedra, std::size_t nodeCount) {
  for (std::size_t node = 0; node < nodeCount; ++node) {
    if (nodeTetrahedra.offsets[node] == nodeTetrahedra.offsets[node + 1]) {
      reject(Reason::UnusedNode, Item::Node, node, "is used by no tetrahedron");
    }
  }
}

bool containsNode(const Tetrahedron &tetrahedron, NodeIndex node) {
  return std::ranges::find(tetrahedron.nodes, node) != tetrahedron.nodes.end();
}

// Check 10: a triangle is a face of a tetrahedron when that tetrahedron
// contains all three of its nodes.
void checkTrianglesOnFaces(std::span<const Triangle> triangles,
                           std::span<const Tetrahedron> tetrahedra,
                           const NodeTetrahedra &nodeTetrahedra) {
  for (std::size_t index = 0; index < triangles.size(); ++index) {
    const auto &[first, second, third] = triangles[index].nodes;
    const auto candidates =
        std::span(nodeTetrahedra.tetrahedra)
            .subspan(nodeTetrahedra.offsets[first],
                     nodeTetrahedra.offsets[first + 1] - nodeTetrahedra.offsets[first]);
    const bool onFace = std::ranges::any_of(candidates, [&](std::size_t candidate) {
      return containsNode(tetrahedra[candidate], second) &&
             containsNode(tetrahedra[candidate], third);
    });
    if (!onFace) {
      reject(Reason::TriangleNotOnTetrahedronFace, Item::Triangle, index,
             "nodes " + std::to_string(first) + ", " + std::to_string(second) + ", " +
                 std::to_string(third) + " are not a face of any tetrahedron");
    }
  }
}

// The smallest accepted shape quality q = V / L_rms^3 (D-68).
constexpr double MINIMUM_QUALITY = 1e-8;

Vector3 difference(const Vector3 &from, const Vector3 &to) {
  return {to.x - from.x, to.y - from.y, to.z - from.z};
}

double squaredLength(const Vector3 &vector) {
  return (vector.x * vector.x) + (vector.y * vector.y) + (vector.z * vector.z);
}

// Checks 11 and 12. Six times the signed volume is the triple product
// (b - a) . ((c - a) x (d - a)) (D-78); the quality divides the volume by the
// cube of the root-mean-square edge length (D-68).
void checkGeometry(std::span<const Tetrahedron> tetrahedra, std::span<const Vector3> nodes) {
  for (std::size_t index = 0; index < tetrahedra.size(); ++index) {
    const auto &[a, b, c, d] = tetrahedra[index].nodes;
    const Vector3 ab = difference(nodes[a], nodes[b]);
    const Vector3 ac = difference(nodes[a], nodes[c]);
    const Vector3 ad = difference(nodes[a], nodes[d]);
    const double tripleProduct = (ab.x * ((ac.y * ad.z) - (ac.z * ad.y))) -
                                 (ab.y * ((ac.x * ad.z) - (ac.z * ad.x))) +
                                 (ab.z * ((ac.x * ad.y) - (ac.y * ad.x)));
    if (tripleProduct < 0.0) {
      reject(Reason::InvertedTetrahedron, Item::Tetrahedron, index,
             "is inverted (negative volume); its nodes are in the wrong order");
    }
    const double sumOfSquaredEdges = squaredLength(ab) + squaredLength(ac) + squaredLength(ad) +
                                     squaredLength(difference(nodes[b], nodes[c])) +
                                     squaredLength(difference(nodes[b], nodes[d])) +
                                     squaredLength(difference(nodes[c], nodes[d]));
    const double rmsEdgeLength = std::sqrt(sumOfSquaredEdges / 6.0);
    const double quality = (tripleProduct / 6.0) / (rmsEdgeLength * rmsEdgeLength * rmsEdgeLength);
    if (quality < MINIMUM_QUALITY) {
      reject(Reason::DegenerateTetrahedron, Item::Tetrahedron, index,
             std::format("is degenerate: shape quality {:.3g} is below {:.3g}", quality,
                         MINIMUM_QUALITY));
    }
  }
}

} // namespace

TetrahedralMesh::TetrahedralMesh(std::vector<Vector3> nodes, std::vector<Tetrahedron> tetrahedra,
                                 std::vector<Triangle> boundaryTriangles,
                                 std::vector<Region> regions)
    : nodes_(std::move(nodes)), tetrahedra_(std::move(tetrahedra)),
      boundaryTriangles_(std::move(boundaryTriangles)), regions_(std::move(regions)) {
  if (tetrahedra_.empty()) {
    reject(Reason::NoTetrahedra, Item::Mesh, 0, "has no tetrahedra");
  }
  checkNodeIndices<Tetrahedron>(tetrahedra_, Item::Tetrahedron, nodes_.size());
  checkNodeIndices<Triangle>(boundaryTriangles_, Item::Triangle, nodes_.size());
  checkRegionIndices<Tetrahedron>(tetrahedra_, Item::Tetrahedron, regions_.size());
  checkRegionIndices<Triangle>(boundaryTriangles_, Item::Triangle, regions_.size());
  checkRegionKinds<Tetrahedron>(tetrahedra_, Item::Tetrahedron, regions_, RegionKind::Volume,
                                "surface");
  checkRegionKinds<Triangle>(boundaryTriangles_, Item::Triangle, regions_, RegionKind::Surface,
                             "volume");
  checkRegionNames(regions_);
  checkRegionsNotEmpty(regions_, tetrahedra_, boundaryTriangles_);
  checkCoordinatesFinite(nodes_);
  const NodeTetrahedra nodeTetrahedra = buildNodeTetrahedra(nodes_.size(), tetrahedra_);
  checkNodesUsed(nodeTetrahedra, nodes_.size());
  checkTrianglesOnFaces(boundaryTriangles_, tetrahedra_, nodeTetrahedra);
  checkGeometry(tetrahedra_, nodes_);
}

std::span<const Vector3> TetrahedralMesh::nodes() const noexcept { return nodes_; }

std::span<const Tetrahedron> TetrahedralMesh::tetrahedra() const noexcept { return tetrahedra_; }

std::span<const Triangle> TetrahedralMesh::boundaryTriangles() const noexcept {
  return boundaryTriangles_;
}

std::span<const Region> TetrahedralMesh::regions() const noexcept { return regions_; }

std::optional<RegionIndex> TetrahedralMesh::findRegion(std::string_view name) const {
  const auto found =
      std::ranges::find_if(regions_, [name](const Region &region) { return region.name == name; });
  if (found == regions_.end()) {
    return std::nullopt;
  }
  return static_cast<RegionIndex>(std::distance(regions_.begin(), found));
}

} // namespace ets
