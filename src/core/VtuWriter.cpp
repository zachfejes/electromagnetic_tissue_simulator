#include "ets/core/VtuWriter.hpp"

#include "NameText.hpp"
#include "ets/core/FieldLocation.hpp"
#include "ets/core/FileError.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/MeshIndex.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace ets {
namespace {

constexpr std::size_t NODES_PER_TETRAHEDRON = 4;
/// The cell array holding each tetrahedron's volume region number (D-103).
constexpr std::string_view REGION_ARRAY_NAME = "region";
constexpr int VTK_TETRA = 10; ///< VTK's cell type code for a 4-node tetrahedron.
/// Longest shortest-form double, such as -2.2250738585072014e-308 (24 characters), with room.
constexpr std::size_t MAX_DOUBLE_TEXT = 32;

/// A double in the shortest form that reads back exactly, independent of the locale (D-106).
std::string doubleText(double value) {
  std::array<char, MAX_DOUBLE_TEXT> text{};
  const std::to_chars_result result = std::to_chars(text.data(), text.data() + text.size(), value);
  return {text.data(), result.ptr};
}

/// Throws FileError naming the path and the system's reason (D-88), for example
/// `cannot write .vtu file "out.vtu": No space left on device`.
[[noreturn]] void rejectFile(const std::string &action, const std::filesystem::path &path) {
  throw FileError("cannot " + action + " .vtu file \"" + path.string() +
                  "\": " + std::generic_category().message(errno));
}

/// Throws InvalidArgumentError naming one member of one field, such as `fields[2].name`.
[[noreturn]] void rejectField(std::size_t index, const std::string &member,
                              const std::string &problem) {
  throw InvalidArgumentError("fields[" + std::to_string(index) + "]." + member + ": " + problem);
}

/// Checks every field against the mesh (D-67, D-104, D-105).
void checkFields(std::span<const VtuField> fields, const TetrahedralMesh &mesh) {
  std::map<std::string_view, std::size_t> firstUses; // field name -> index of its first use
  for (std::size_t index = 0; index < fields.size(); ++index) {
    const VtuField &field = fields[index];
    if (field.name.empty()) {
      rejectField(index, "name", "must not be empty");
    }
    if (const std::optional<detail::NameTextProblem> problem =
            detail::findNameTextProblem(field.name)) {
      rejectField(index, "name",
                  "\"" + detail::escapedName(field.name) + "\" " + problem->description);
    }
    if (field.name == REGION_ARRAY_NAME) {
      rejectField(index, "name", "\"region\" is reserved for the region index array");
    }
    if (const auto [earlier, added] = firstUses.emplace(field.name, index); !added) {
      rejectField(index, "name",
                  "\"" + field.name + "\" is already used by fields[" +
                      std::to_string(earlier->second) + "]");
    }
    if (field.components != 1 && field.components != 3) {
      rejectField(index, "components", "must be 1 or 3, not " + std::to_string(field.components));
    }
    const bool atPoints = field.location == FieldLocation::Point;
    const std::size_t items = atPoints ? mesh.nodes().size() : mesh.tetrahedra().size();
    const auto components = static_cast<std::size_t>(field.components);
    if (field.values.size() != items * components) {
      rejectField(index, "values",
                  "has " + std::to_string(field.values.size()) + " values, but " +
                      std::to_string(items) + (atPoints ? " nodes" : " tetrahedra") + " with " +
                      std::to_string(components) +
                      (components == 1 ? " component" : " components") + " need " +
                      std::to_string(items * components));
    }
    for (std::size_t value = 0; value < field.values.size(); ++value) {
      if (!std::isfinite(field.values[value])) {
        rejectField(index, "values[" + std::to_string(value) + "]",
                    "must be finite, not " + doubleText(field.values[value]));
      }
    }
  }
}

/// The text with XML's special characters escaped, for use in an attribute value (D-104).
std::string xmlEscaped(std::string_view text) {
  std::string escaped;
  for (const char character : text) {
    switch (character) {
    case '&':
      escaped += "&amp;";
      break;
    case '<':
      escaped += "&lt;";
      break;
    case '>':
      escaped += "&gt;";
      break;
    case '"':
      escaped += "&quot;";
      break;
    case '\'':
      escaped += "&apos;";
      break;
    default:
      escaped += character;
    }
  }
  return escaped;
}

/// Numbers the volume regions 0…V−1 in mesh order (D-103): the result maps a mesh
/// region index to that number. Entries for surface regions are unused.
std::vector<std::uint32_t> volumeNumbers(const TetrahedralMesh &mesh) {
  std::vector<std::uint32_t> numbers(mesh.regions().size());
  std::uint32_t next = 0;
  for (std::size_t region = 0; region < numbers.size(); ++region) {
    if (mesh.regions()[region].kind == RegionKind::Volume) {
      numbers[region] = next++;
    }
  }
  return numbers;
}

/// The names of the volume regions, in mesh order: name i belongs to volume number i.
std::vector<std::string_view> volumeNames(const TetrahedralMesh &mesh) {
  std::vector<std::string_view> names;
  for (const Region &region : mesh.regions()) {
    if (region.kind == RegionKind::Volume) {
      names.emplace_back(region.name);
    }
  }
  return names;
}

/// Writes the fields at one location as Float64 data arrays, in list order.
void writeFields(std::ostream &out, std::span<const VtuField> fields, FieldLocation location) {
  for (const VtuField &field : fields) {
    if (field.location != location) {
      continue;
    }
    out << "<DataArray type=\"Float64\" Name=\"" << xmlEscaped(field.name)
        << "\" NumberOfComponents=\"" << field.components << "\">";
    for (const double value : field.values) {
      out << doubleText(value) << ' ';
    }
    out << "</DataArray>";
  }
}

} // namespace

void writeVtu(const std::filesystem::path &path, const TetrahedralMesh &mesh,
              std::span<const VtuField> fields, VtuEncoding encoding) {
  if (path.extension() != ".vtu") {
    throw InvalidArgumentError("path \"" + path.string() + "\": must end in \".vtu\"");
  }
  if (encoding == VtuEncoding::Binary) {
    throw InvalidArgumentError("encoding: binary .vtu output is not supported yet");
  }
  checkFields(fields, mesh);
  std::ofstream out(path);
  if (!out) {
    rejectFile("open", path);
  }
  out << "<?xml version=\"1.0\"?>\n<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" "
         "byte_order=\"LittleEndian\" header_type=\"UInt64\"><UnstructuredGrid>";
  const std::vector<std::string_view> names = volumeNames(mesh);
  out << "<FieldData><Array type=\"String\" Name=\"region_names\" NumberOfTuples=\"" << names.size()
      << "\">";
  for (const std::string_view name : names) {
    for (const char character : name) {
      out << static_cast<unsigned>(static_cast<unsigned char>(character)) << ' ';
    }
    out << "0 ";
  }
  out << "</Array></FieldData><Piece NumberOfPoints=\"" << mesh.nodes().size()
      << "\" NumberOfCells=\"" << mesh.tetrahedra().size() << "\"><PointData>";
  writeFields(out, fields, FieldLocation::Point);
  out << "</PointData><CellData><DataArray type=\"UInt32\" Name=\"region\">";
  const std::vector<std::uint32_t> numbers = volumeNumbers(mesh);
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    out << numbers[tetrahedron.region] << ' ';
  }
  out << "</DataArray>";
  writeFields(out, fields, FieldLocation::Cell);
  out << "</CellData><Points><DataArray type=\"Float64\" NumberOfComponents=\"3\">";
  for (const Vector3 &node : mesh.nodes()) {
    for (const double coordinate : {node.x, node.y, node.z}) {
      out << doubleText(coordinate) << ' ';
    }
  }
  out << "</DataArray></Points><Cells>"
         "<DataArray type=\"Int64\" Name=\"connectivity\">";
  for (const Tetrahedron &tetrahedron : mesh.tetrahedra()) {
    for (const NodeIndex node : tetrahedron.nodes) {
      out << node << ' ';
    }
  }
  out << "</DataArray><DataArray type=\"Int64\" Name=\"offsets\">";
  for (std::size_t cell = 1; cell <= mesh.tetrahedra().size(); ++cell) {
    out << cell * NODES_PER_TETRAHEDRON << ' ';
  }
  out << "</DataArray><DataArray type=\"UInt8\" Name=\"types\">";
  for (std::size_t cell = 0; cell < mesh.tetrahedra().size(); ++cell) {
    out << VTK_TETRA << ' ';
  }
  out << "</DataArray></Cells></Piece></UnstructuredGrid></VTKFile>\n";
  out.close();
  if (!out) {
    rejectFile("write", path);
  }
}

} // namespace ets
