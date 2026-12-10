#include "ets/core/MshReader.hpp"

#include "ets/core/FileError.hpp"
#include "ets/core/FileLocation.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshFormatError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/MeshValidationError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Triangle.hpp"
#include "ets/core/Vector3.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ets {

namespace {

using Reason = MeshValidationError::Reason;
using Item = MeshValidationError::Item;

// Gmsh element types (see the Gmsh reference manual, "MSH file format").
constexpr int GMSH_LINE = 1;
constexpr int GMSH_TRIANGLE = 2;
constexpr int GMSH_TETRAHEDRON = 4;
constexpr int GMSH_POINT = 15;

constexpr int VOLUME_DIMENSION = 3;
constexpr int SURFACE_DIMENSION = 2;

// One line of the file, without its line ending, with its 1-based number.
struct Line {
  std::string_view text;
  std::uint64_t number;
};

// A `$Name` … `$EndName` section: its body lines and where it starts.
struct Section {
  std::string name;
  std::uint64_t headerLine;
  std::vector<Line> body;
};

std::string_view trimRight(std::string_view text) {
  const std::size_t end = text.find_last_not_of(" \t\r");
  return end == std::string_view::npos ? std::string_view{} : text.substr(0, end + 1);
}

// Reads tokens from one line, reporting problems at that line.
class Tokens {
public:
  Tokens(const Line &line, const std::filesystem::path &path) : line_(line), path_(&path) {}

  [[noreturn]] void fail(const std::string &problem) const {
    throw MeshFormatError({.path = *path_, .line = line_.number, .gmshTag = std::nullopt},
                          path_->filename().string() + ", line " + std::to_string(line_.number) +
                              ": " + problem);
  }

  std::string_view next(std::string_view what) {
    const std::size_t start = line_.text.find_first_not_of(" \t", position_);
    if (start == std::string_view::npos) {
      fail("expected " + std::string(what) + ", found the end of the line");
    }
    const std::size_t end = line_.text.find_first_of(" \t", start);
    position_ = (end == std::string_view::npos) ? line_.text.size() : end;
    return line_.text.substr(start, position_ - start);
  }

  // A non-negative integer. Every integer in a .msh 4.1 header or entry is one.
  std::uint64_t integer(std::string_view what) {
    const std::string_view token = next(what);
    std::uint64_t value = 0;
    requireWholeToken(std::from_chars(token.data(), token.data() + token.size(), value), token,
                      what);
    return value;
  }

  double real(std::string_view what) {
    const std::string_view token = next(what);
    double value = 0.0;
    requireWholeToken(std::from_chars(token.data(), token.data() + token.size(), value), token,
                      what);
    return value;
  }

  std::uint64_t tag(std::string_view what) {
    const std::uint64_t value = integer(what);
    if (value == 0) {
      fail(std::string(what) + " must be a positive integer");
    }
    return value;
  }

  // A double-quoted name, which may contain spaces.
  std::string quoted(std::string_view what) {
    const std::size_t open = line_.text.find('"', position_);
    const std::size_t close =
        (open == std::string_view::npos) ? open : line_.text.find('"', open + 1);
    if (close == std::string_view::npos) {
      fail("expected " + std::string(what) + " in double quotes");
    }
    position_ = close + 1;
    return std::string(line_.text.substr(open + 1, close - open - 1));
  }

  void end() const {
    if (line_.text.find_first_not_of(" \t", position_) != std::string_view::npos) {
      fail("unexpected text after the expected values");
    }
  }

private:
  // Fails unless the whole token parsed as a number in range.
  void requireWholeToken(std::from_chars_result result, std::string_view token,
                         std::string_view what) const {
    if (result.ec != std::errc{} || result.ptr != token.data() + token.size()) {
      fail("expected " + std::string(what) + ", found \"" + std::string(token) + "\"");
    }
  }

  Line line_;
  const std::filesystem::path *path_;
  std::size_t position_ = 0;
};

std::string readFile(const std::filesystem::path &path) {
  const std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw FileError("cannot open mesh file \"" + path.string() +
                    "\": " + std::generic_category().message(errno));
  }
  std::ostringstream contents;
  contents << file.rdbuf();
  return std::move(contents).str();
}

std::vector<Section> splitSections(std::string_view contents, const std::filesystem::path &path) {
  std::vector<Section> sections;
  std::optional<Section> open;
  std::uint64_t number = 0;
  std::size_t position = 0;
  while (position < contents.size()) {
    const std::size_t end = contents.find('\n', position);
    const std::size_t length =
        (end == std::string_view::npos) ? contents.size() - position : end - position;
    const Line line{.text = trimRight(contents.substr(position, length)), .number = ++number};
    position += length + 1;
    if (open.has_value()) {
      if (line.text == "$End" + open->name) {
        sections.push_back(std::move(*open));
        open.reset();
      } else {
        open->body.push_back(line);
      }
    } else if (line.text.starts_with('$')) {
      open =
          Section{.name = std::string(line.text.substr(1)), .headerLine = line.number, .body = {}};
    } else if (!line.text.empty()) {
      Tokens(line, path).fail("unexpected text outside a section");
    }
  }
  if (open.has_value()) {
    Tokens({.text = "", .number = open->headerLine}, path)
        .fail("section $" + open->name + " has no $End" + open->name);
  }
  return sections;
}

// Reads the body of one section line by line, failing clearly if it runs out.
class SectionReader {
public:
  SectionReader(const Section &section, const std::filesystem::path &path)
      : section_(&section), path_(&path) {}

  Tokens nextLine() {
    if (next_ >= section_->body.size()) {
      Tokens({.text = "", .number = section_->headerLine}, *path_)
          .fail("section $" + section_->name + " ends before all its entries");
    }
    return {section_->body[next_++], *path_};
  }

  [[nodiscard]] std::uint64_t lineNumber() const { return section_->body[next_ - 1].number; }

  void end() const {
    if (next_ < section_->body.size()) {
      Tokens(section_->body[next_], *path_)
          .fail("unexpected extra line in section $" + section_->name);
    }
  }

private:
  const Section *section_;
  const std::filesystem::path *path_;
  std::size_t next_ = 0;
};

struct PhysicalName {
  int dimension;
  int tag;
  std::string name;
  std::uint64_t line;
};

struct Entity {
  std::vector<int> physicalTags;
  std::uint64_t line = 0;
};

struct Node {
  Vector3 position{};
  std::uint64_t line = 0;
};

template <std::size_t Count> struct FileElement {
  std::uint64_t tag;
  std::array<std::uint64_t, Count> nodes;
  int entityTag;
  std::uint64_t line;
};

// Everything read from the file, before it is turned into a mesh.
struct MshContents {
  std::vector<PhysicalName> physicalNames;
  std::map<std::pair<int, int>, Entity> entities; // (dimension, tag) -> entity
  std::unordered_map<std::uint64_t, Node> nodes;  // Gmsh tag -> node
  std::vector<FileElement<4>> tetrahedra;
  std::vector<FileElement<3>> triangles;
};

const Section *findSection(const std::vector<Section> &sections, std::string_view name) {
  const auto found = std::ranges::find_if(
      sections, [name](const Section &section) { return section.name == name; });
  return found == sections.end() ? nullptr : &*found;
}

const Section &requireSection(const std::vector<Section> &sections, std::string_view name,
                              const std::filesystem::path &path) {
  const Section *section = findSection(sections, name);
  if (section == nullptr) {
    throw MeshFormatError({.path = path, .line = std::nullopt, .gmshTag = std::nullopt},
                          path.filename().string() + ": missing $" + std::string(name) +
                              " section");
  }
  return *section;
}

void readMeshFormat(const Section &section, const std::filesystem::path &path) {
  SectionReader reader(section, path);
  Tokens tokens = reader.nextLine();
  const std::string_view version = tokens.next("the format version");
  if (version != "4.1") {
    tokens.fail("unsupported .msh version " + std::string(version) + "; only 4.1 is read");
  }
  if (tokens.integer("the file type") != 0) {
    tokens.fail("binary .msh files are not supported; save the mesh as ASCII "
                "(Gmsh option Mesh.Binary = 0)");
  }
  static_cast<void>(tokens.integer("the data size"));
  tokens.end();
  reader.end();
}

std::vector<PhysicalName> readPhysicalNames(const Section &section,
                                            const std::filesystem::path &path) {
  SectionReader reader(section, path);
  Tokens header = reader.nextLine();
  const auto count = header.integer("the number of physical names");
  header.end();
  std::vector<PhysicalName> names;
  for (std::size_t index = 0; index < count; ++index) {
    Tokens tokens = reader.nextLine();
    const auto dimension = static_cast<int>(tokens.integer("a physical group dimension"));
    const auto tag = static_cast<int>(tokens.integer("a physical group tag"));
    std::string name = tokens.quoted("a physical group name");
    tokens.end();
    names.push_back(
        {.dimension = dimension, .tag = tag, .name = std::move(name), .line = reader.lineNumber()});
  }
  reader.end();
  return names;
}

std::map<std::pair<int, int>, Entity> readEntities(const Section &section,
                                                   const std::filesystem::path &path) {
  SectionReader reader(section, path);
  Tokens header = reader.nextLine();
  std::array<std::size_t, 4> counts{};
  for (std::size_t &count : counts) {
    count = header.integer("an entity count");
  }
  header.end();
  std::map<std::pair<int, int>, Entity> entities;
  for (std::size_t dimension = 0; dimension < counts.size(); ++dimension) {
    for (std::size_t index = 0; index < counts.at(dimension); ++index) {
      Tokens tokens = reader.nextLine();
      const auto tag = static_cast<int>(tokens.integer("an entity tag"));
      // Points have a position; curves, surfaces and volumes have a bounding box.
      const std::size_t coordinates = (dimension == 0) ? 3 : 6;
      for (std::size_t coordinate = 0; coordinate < coordinates; ++coordinate) {
        static_cast<void>(tokens.real("an entity coordinate"));
      }
      const auto physicalCount = tokens.integer("the number of physical tags");
      Entity entity{.physicalTags = {}, .line = reader.lineNumber()};
      for (std::size_t physical = 0; physical < physicalCount; ++physical) {
        entity.physicalTags.push_back(static_cast<int>(tokens.integer("a physical tag")));
      }
      // Bounding entities (curves, surfaces, volumes) aren't needed.
      entities[{static_cast<int>(dimension), tag}] = std::move(entity);
    }
  }
  reader.end();
  return entities;
}

std::unordered_map<std::uint64_t, Node>
readNodes(const Section &section, const std::filesystem::path &path, double lengthScale) {
  SectionReader reader(section, path);
  Tokens header = reader.nextLine();
  const auto blockCount = header.integer("the number of node blocks");
  static_cast<void>(header.integer("the number of nodes"));
  static_cast<void>(header.integer("the smallest node tag"));
  static_cast<void>(header.integer("the largest node tag"));
  header.end();
  std::unordered_map<std::uint64_t, Node> nodes;
  for (std::size_t block = 0; block < blockCount; ++block) {
    Tokens blockHeader = reader.nextLine();
    static_cast<void>(blockHeader.integer("the entity dimension"));
    static_cast<void>(blockHeader.integer("the entity tag"));
    static_cast<void>(blockHeader.integer("the parametric flag"));
    const auto count = blockHeader.integer("the number of nodes in the block");
    blockHeader.end();
    std::vector<std::uint64_t> tags;
    for (std::size_t node = 0; node < count; ++node) {
      Tokens tokens = reader.nextLine();
      tags.push_back(tokens.tag("a node tag"));
      tokens.end();
    }
    for (const std::uint64_t tag : tags) {
      Tokens tokens = reader.nextLine();
      const Vector3 position{tokens.real("an x coordinate") * lengthScale,
                             tokens.real("a y coordinate") * lengthScale,
                             tokens.real("a z coordinate") * lengthScale};
      // Parametric coordinates, if any, follow on the same line and aren't needed.
      if (!nodes.emplace(tag, Node{.position = position, .line = reader.lineNumber()}).second) {
        tokens.fail("node tag " + std::to_string(tag) + " appears more than once");
      }
    }
  }
  reader.end();
  return nodes;
}

template <std::size_t Count>
FileElement<Count> readElementNodes(Tokens &tokens, std::uint64_t tag, int entityTag,
                                    std::uint64_t line) {
  FileElement<Count> element{.tag = tag, .nodes = {}, .entityTag = entityTag, .line = line};
  for (std::uint64_t &node : element.nodes) {
    node = tokens.tag("a node tag");
  }
  tokens.end();
  return element;
}

void readElements(const Section &section, const std::filesystem::path &path,
                  MshContents &contents) {
  SectionReader reader(section, path);
  Tokens header = reader.nextLine();
  const auto blockCount = header.integer("the number of element blocks");
  static_cast<void>(header.integer("the number of elements"));
  static_cast<void>(header.integer("the smallest element tag"));
  static_cast<void>(header.integer("the largest element tag"));
  header.end();
  std::unordered_map<std::uint64_t, std::uint64_t> seenTags;
  for (std::size_t block = 0; block < blockCount; ++block) {
    Tokens blockHeader = reader.nextLine();
    const auto dimension = static_cast<int>(blockHeader.integer("the entity dimension"));
    const auto entityTag = static_cast<int>(blockHeader.integer("the entity tag"));
    const auto type = static_cast<int>(blockHeader.integer("the element type"));
    const auto count = blockHeader.integer("the number of elements in the block");
    blockHeader.end();
    if (!contents.entities.contains({dimension, entityTag})) {
      blockHeader.fail("element block refers to entity (" + std::to_string(dimension) + ", " +
                       std::to_string(entityTag) + "), which is not in $Entities");
    }
    if (type != GMSH_TETRAHEDRON && type != GMSH_TRIANGLE && type != GMSH_LINE &&
        type != GMSH_POINT) {
      blockHeader.fail("element type " + std::to_string(type) +
                       " is not supported; only 4-node tetrahedra (type 4) and 3-node triangles "
                       "(type 2) are read, and points and lines are ignored");
    }
    for (std::size_t element = 0; element < count; ++element) {
      Tokens tokens = reader.nextLine();
      const std::uint64_t tag = tokens.tag("an element tag");
      if (!seenTags.emplace(tag, reader.lineNumber()).second) {
        tokens.fail("element tag " + std::to_string(tag) + " appears more than once");
      }
      if (type == GMSH_TETRAHEDRON) {
        contents.tetrahedra.push_back(
            readElementNodes<4>(tokens, tag, entityTag, reader.lineNumber()));
      } else if (type == GMSH_TRIANGLE) {
        contents.triangles.push_back(
            readElementNodes<3>(tokens, tag, entityTag, reader.lineNumber()));
      }
    }
  }
  reader.end();
}

std::string locationText(const FileLocation &location) {
  std::string text = location.path.filename().string();
  if (location.line.has_value()) {
    text += ", line " + std::to_string(*location.line);
  }
  return text;
}

[[noreturn]] void rejectFromFile(Reason reason, Item item, std::size_t index,
                                 const FileLocation &location, const std::string &problem) {
  throw MeshValidationError(reason, item, index, locationText(location) + ": " + problem, location);
}

// Turns the file's contents into a mesh, checking the group rules (D-63, D-87).
class MeshBuilder {
public:
  MeshBuilder(const MshContents &contents, const std::filesystem::path &path)
      : contents_(&contents), path_(&path) {}

  TetrahedralMesh build() {
    buildRegions();
    const std::vector<Tetrahedron> tetrahedra = buildTetrahedra();
    std::vector<Triangle> triangles = buildTriangles();
    try {
      return {std::move(nodes_), tetrahedra, std::move(triangles), std::move(regions_)};
    } catch (const MeshValidationError &error) {
      const FileLocation location = locate(error.item(), error.index());
      throw MeshValidationError(error.reason(), error.item(), error.index(),
                                locationText(location) + tagText(location) + ": " + error.what(),
                                location);
    }
  }

private:
  static std::string tagText(const FileLocation &location) {
    return location.gmshTag.has_value() ? " (Gmsh tag " + std::to_string(*location.gmshTag) + ")"
                                        : "";
  }

  void buildRegions() {
    for (const PhysicalName &physical : contents_->physicalNames) {
      if (physical.dimension != VOLUME_DIMENSION && physical.dimension != SURFACE_DIMENSION) {
        continue;
      }
      regionIndices_[{physical.dimension, physical.tag}] =
          static_cast<RegionIndex>(regions_.size());
      regions_.push_back({.name = physical.name,
                          .kind = physical.dimension == VOLUME_DIMENSION ? RegionKind::Volume
                                                                         : RegionKind::Surface,
                          .gmshTag = physical.tag});
      regionSources_.push_back(&physical);
    }
  }

  // The region of an element, from its entity's physical groups.
  std::optional<RegionIndex> regionOf(int dimension, int entityTag, Item item, std::size_t index,
                                      const FileLocation &location) const {
    const Entity &entity = contents_->entities.at({dimension, entityTag});
    if (entity.physicalTags.size() > 1) {
      rejectFromFile(Reason::ElementInSeveralGroups, item, index, location,
                     "the element is in " + std::to_string(entity.physicalTags.size()) +
                         " physical groups; it must be in exactly one");
    }
    if (entity.physicalTags.empty()) {
      return std::nullopt;
    }
    const auto found = regionIndices_.find({dimension, entity.physicalTags.front()});
    if (found == regionIndices_.end()) {
      rejectFromFile(Reason::UnnamedGroup, Item::Region, 0,
                     {.path = *path_,
                      .line = entity.line,
                      .gmshTag = static_cast<std::uint64_t>(entity.physicalTags.front())},
                     "physical group " + std::to_string(entity.physicalTags.front()) +
                         " has no name in $PhysicalNames");
    }
    return found->second;
  }

  NodeIndex nodeIndex(std::uint64_t tag, Item item, std::size_t index,
                      const FileLocation &location) {
    if (!contents_->nodes.contains(tag)) {
      throw MeshFormatError(location, locationText(location) + ": node tag " + std::to_string(tag) +
                                          " is not in $Nodes");
    }
    const auto found = nodeIndices_.find(tag);
    if (found == nodeIndices_.end()) {
      rejectFromFile(Reason::TriangleNotOnTetrahedronFace, item, index, location,
                     "node " + std::to_string(tag) + " is not used by any tetrahedron");
    }
    return found->second;
  }

  std::vector<Tetrahedron> buildTetrahedra() {
    std::vector<std::uint64_t> usedTags;
    for (const FileElement<4> &element : contents_->tetrahedra) {
      for (const std::uint64_t tag : element.nodes) {
        if (!contents_->nodes.contains(tag)) {
          const FileLocation location{.path = *path_, .line = element.line, .gmshTag = element.tag};
          throw MeshFormatError(location, locationText(location) + ": node tag " +
                                              std::to_string(tag) + " is not in $Nodes");
        }
        usedTags.push_back(tag);
      }
    }
    std::ranges::sort(usedTags);
    const auto [first, last] = std::ranges::unique(usedTags);
    usedTags.erase(first, last);
    for (const std::uint64_t tag : usedTags) {
      nodeIndices_[tag] = static_cast<NodeIndex>(nodes_.size());
      nodes_.push_back(contents_->nodes.at(tag).position);
      nodeSources_.push_back(tag);
    }

    std::vector<Tetrahedron> tetrahedra;
    for (std::size_t index = 0; index < contents_->tetrahedra.size(); ++index) {
      const FileElement<4> &element = contents_->tetrahedra[index];
      const FileLocation location{.path = *path_, .line = element.line, .gmshTag = element.tag};
      const std::optional<RegionIndex> region =
          regionOf(VOLUME_DIMENSION, element.entityTag, Item::Tetrahedron, index, location);
      if (!region.has_value()) {
        rejectFromFile(Reason::UngroupedTetrahedron, Item::Tetrahedron, index, location,
                       "tetrahedron " + std::to_string(element.tag) +
                           " is in no volume physical group");
      }
      Tetrahedron tetrahedron{.nodes = {}, .region = *region};
      for (std::size_t corner = 0; corner < element.nodes.size(); ++corner) {
        tetrahedron.nodes.at(corner) = nodeIndices_.at(element.nodes.at(corner));
      }
      tetrahedra.push_back(tetrahedron);
    }
    return tetrahedra;
  }

  std::vector<Triangle> buildTriangles() {
    std::vector<Triangle> triangles;
    for (const FileElement<3> &element : contents_->triangles) {
      const FileLocation location{.path = *path_, .line = element.line, .gmshTag = element.tag};
      const std::size_t index = triangles.size();
      const std::optional<RegionIndex> region =
          regionOf(SURFACE_DIMENSION, element.entityTag, Item::Triangle, index, location);
      if (!region.has_value()) {
        continue; // Triangles in no surface group are ignored (D-63).
      }
      Triangle triangle{.nodes = {}, .region = *region};
      for (std::size_t corner = 0; corner < element.nodes.size(); ++corner) {
        triangle.nodes.at(corner) =
            nodeIndex(element.nodes.at(corner), Item::Triangle, index, location);
      }
      triangles.push_back(triangle);
      triangleSources_.push_back(&element);
    }
    return triangles;
  }

  // Where in the file a mesh item came from, for a constructor error (D-86).
  [[nodiscard]] FileLocation locate(Item item, std::size_t index) const {
    if (item == Item::Node) {
      return nodeLocation(nodeSources_.at(index));
    }
    if (item == Item::Tetrahedron) {
      return elementLocation(contents_->tetrahedra.at(index));
    }
    if (item == Item::Triangle) {
      return elementLocation(*triangleSources_.at(index));
    }
    if (item == Item::Region) {
      return regionLocation(*regionSources_.at(index));
    }
    return {.path = *path_, .line = std::nullopt, .gmshTag = std::nullopt};
  }

  [[nodiscard]] FileLocation nodeLocation(std::uint64_t tag) const {
    return {.path = *path_, .line = contents_->nodes.at(tag).line, .gmshTag = tag};
  }

  template <std::size_t Count>
  [[nodiscard]] FileLocation elementLocation(const FileElement<Count> &element) const {
    return {.path = *path_, .line = element.line, .gmshTag = element.tag};
  }

  [[nodiscard]] FileLocation regionLocation(const PhysicalName &physical) const {
    return {
        .path = *path_, .line = physical.line, .gmshTag = static_cast<std::uint64_t>(physical.tag)};
  }

  const MshContents *contents_;
  const std::filesystem::path *path_;
  std::vector<Vector3> nodes_;
  std::vector<Region> regions_;
  std::map<std::pair<int, int>, RegionIndex> regionIndices_;
  std::unordered_map<std::uint64_t, NodeIndex> nodeIndices_;
  std::vector<std::uint64_t> nodeSources_;
  std::vector<const PhysicalName *> regionSources_;
  std::vector<const FileElement<3> *> triangleSources_;
};

} // namespace

TetrahedralMesh readMsh(const std::filesystem::path &path, double lengthScale) {
  if (!std::isfinite(lengthScale) || lengthScale <= 0.0) {
    throw InvalidArgumentError("readMsh: lengthScale must be positive and finite");
  }
  const std::string text = readFile(path);
  const std::vector<Section> sections = splitSections(text, path);
  for (const char *unsupported : {"PartitionedEntities", "Periodic"}) {
    if (const Section *section = findSection(sections, unsupported); section != nullptr) {
      Tokens({.text = "", .number = section->headerLine}, path)
          .fail("$" + std::string(unsupported) + " is not supported (D-55)");
    }
  }
  readMeshFormat(requireSection(sections, "MeshFormat", path), path);
  MshContents contents;
  contents.physicalNames = readPhysicalNames(requireSection(sections, "PhysicalNames", path), path);
  contents.entities = readEntities(requireSection(sections, "Entities", path), path);
  contents.nodes = readNodes(requireSection(sections, "Nodes", path), path, lengthScale);
  readElements(requireSection(sections, "Elements", path), path, contents);
  return MeshBuilder(contents, path).build();
}

} // namespace ets
