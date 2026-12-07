#include "ets/core/VtuWriter.hpp"

#include "DoubleText.hpp"
#include "VtuArgumentCheck.hpp"
#include "ets/core/FieldLocation.hpp"
#include "ets/core/FileError.hpp"
#include "ets/core/Region.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace ets {
namespace {

constexpr std::size_t NODES_PER_TETRAHEDRON = 4;
constexpr int VTK_TETRA = 10; ///< VTK's cell type code for a 4-node tetrahedron.

/// Throws FileError naming the path and the system's reason (D-88), for example
/// `cannot write .vtu file "out.vtu": No space left on device`.
[[noreturn]] void rejectFile(const std::string &action, const std::filesystem::path &path) {
  throw FileError("cannot " + action + " .vtu file \"" + path.string() +
                  "\": " + std::generic_category().message(errno));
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

/// Writes one array of an ASCII file (D-108): its start tag, indented by `indent`
/// spaces, with the given attributes and `format="ascii"`; then each tuple on its own
/// line, indented two spaces more, written by `writeTuple(tupleIndex)`; then its end tag.
template <typename WriteTuple>
void writeArray(std::ostream &out, std::size_t indent, std::string_view element,
                const std::string &attributes, std::size_t tupleCount,
                const WriteTuple &writeTuple) {
  const std::string startIndent(indent, ' ');
  const std::string tupleIndent(indent + 2, ' ');
  out << startIndent << '<' << element << ' ' << attributes << " format=\"ascii\">\n";
  for (std::size_t tuple = 0; tuple < tupleCount; ++tuple) {
    out << tupleIndent;
    writeTuple(tuple);
    out << '\n';
  }
  out << startIndent << "</" << element << ">\n";
}

/// Writes values separated by single spaces.
template <typename Range, typename Format>
void writeJoined(std::ostream &out, const Range &values, const Format &format) {
  std::string_view separator;
  for (const auto &value : values) {
    out << separator << format(value);
    separator = " ";
  }
}

constexpr std::size_t DATA_ARRAY_INDENT = 8; ///< Inside <Piece> and one of its sections.

/// Writes the names of the volume regions as `region_names`, in VTK's ASCII string
/// form: each name's bytes as numbers 0-255, then 0 (D-103).
void writeRegionNames(std::ostream &out, const TetrahedralMesh &mesh) {
  constexpr std::size_t FIELD_DATA_ARRAY_INDENT = 6;
  const std::vector<std::string_view> names = volumeNames(mesh);
  out << "    <FieldData>\n";
  writeArray(out, FIELD_DATA_ARRAY_INDENT, "Array",
             "type=\"String\" Name=\"region_names\" NumberOfTuples=\"" +
                 std::to_string(names.size()) + "\"",
             names.size(), [&](std::size_t tuple) {
               for (const char character : names[tuple]) {
                 out << static_cast<unsigned>(static_cast<unsigned char>(character)) << ' ';
               }
               out << '0';
             });
  out << "    </FieldData>\n";
}

/// Writes the fields at one location as Float64 data arrays, in list order.
void writeFields(std::ostream &out, std::span<const VtuField> fields, FieldLocation location) {
  for (const VtuField &field : fields) {
    if (field.location != location) {
      continue;
    }
    const auto components = static_cast<std::size_t>(field.components);
    writeArray(out, DATA_ARRAY_INDENT, "DataArray",
               "type=\"Float64\" Name=\"" + xmlEscaped(field.name) + "\" NumberOfComponents=\"" +
                   std::to_string(components) + "\"",
               field.values.size() / components, [&](std::size_t tuple) {
                 writeJoined(
                     out,
                     std::span<const double>(field.values).subspan(tuple * components, components),
                     detail::shortestText);
               });
  }
}

/// Writes the point data: the point fields.
void writePointData(std::ostream &out, std::span<const VtuField> fields) {
  out << "      <PointData>\n";
  writeFields(out, fields, FieldLocation::Point);
  out << "      </PointData>\n";
}

/// Writes the cell data: each tetrahedron's volume region number (D-103), then the cell fields.
void writeCellData(std::ostream &out, const TetrahedralMesh &mesh,
                   std::span<const VtuField> fields) {
  const std::vector<std::uint32_t> numbers = volumeNumbers(mesh);
  const std::span<const Tetrahedron> tetrahedra = mesh.tetrahedra();
  out << "      <CellData>\n";
  writeArray(out, DATA_ARRAY_INDENT, "DataArray",
             "type=\"UInt32\" Name=\"" + std::string(detail::VTU_REGION_ARRAY_NAME) + "\"",
             tetrahedra.size(), [&](std::size_t cell) { out << numbers[tetrahedra[cell].region]; });
  writeFields(out, fields, FieldLocation::Cell);
  out << "      </CellData>\n";
}

/// Writes the node coordinates, in metres.
void writePoints(std::ostream &out, const TetrahedralMesh &mesh) {
  const std::span<const Vector3> nodes = mesh.nodes();
  out << "      <Points>\n";
  writeArray(out, DATA_ARRAY_INDENT, "DataArray", "type=\"Float64\" NumberOfComponents=\"3\"",
             nodes.size(), [&](std::size_t node) {
               writeJoined(out, std::array{nodes[node].x, nodes[node].y, nodes[node].z},
                           detail::shortestText);
             });
  out << "      </Points>\n";
}

/// Writes the cells: every tetrahedron's nodes, where each one's nodes end, and its type.
void writeCells(std::ostream &out, const TetrahedralMesh &mesh) {
  const std::span<const Tetrahedron> tetrahedra = mesh.tetrahedra();
  const auto asIs = [](auto value) { return value; };
  out << "      <Cells>\n";
  writeArray(out, DATA_ARRAY_INDENT, "DataArray", "type=\"Int64\" Name=\"connectivity\"",
             tetrahedra.size(),
             [&](std::size_t cell) { writeJoined(out, tetrahedra[cell].nodes, asIs); });
  writeArray(out, DATA_ARRAY_INDENT, "DataArray", "type=\"Int64\" Name=\"offsets\"",
             tetrahedra.size(),
             [&](std::size_t cell) { out << (cell + 1) * NODES_PER_TETRAHEDRON; });
  writeArray(out, DATA_ARRAY_INDENT, "DataArray", "type=\"UInt8\" Name=\"types\"",
             tetrahedra.size(), [&](std::size_t /*cell*/) { out << VTK_TETRA; });
  out << "      </Cells>\n";
}

} // namespace

void writeVtu(const std::filesystem::path &path, const TetrahedralMesh &mesh,
              std::span<const VtuField> fields, VtuEncoding encoding) {
  detail::checkVtuArguments(path, mesh, fields, encoding);
  std::ofstream out(path);
  if (!out) {
    rejectFile("open", path);
  }
  out << "<?xml version=\"1.0\"?>\n"
         "<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" byte_order=\"LittleEndian\" "
         "header_type=\"UInt64\">\n"
         "  <UnstructuredGrid>\n";
  writeRegionNames(out, mesh);
  out << "    <Piece NumberOfPoints=\"" << mesh.nodes().size() << "\" NumberOfCells=\""
      << mesh.tetrahedra().size() << "\">\n";
  writePointData(out, fields);
  writeCellData(out, mesh, fields);
  writePoints(out, mesh);
  writeCells(out, mesh);
  out << "    </Piece>\n"
         "  </UnstructuredGrid>\n"
         "</VTKFile>\n";
  out.close();
  if (!out) {
    rejectFile("write", path);
  }
}

} // namespace ets
