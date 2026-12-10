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
#include <bit>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <ios>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace ets {
namespace {

constexpr std::size_t NODES_PER_TETRAHEDRON = 4;
constexpr std::uint8_t VTK_TETRA = 10; ///< VTK's cell type code for a 4-node tetrahedron.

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

constexpr std::size_t DATA_ARRAY_INDENT = 8; ///< Inside <Piece> and one of its sections.

// Binary blocks are copies of the values' memory, and the file declares little-endian
// byte order (D-108), so the writer is only built where that is the native order.
static_assert(std::endian::native == std::endian::little,
              "binary .vtu output assumes a little-endian machine");

/// Writes the data arrays of one file in its encoding (D-114). In an ASCII file each
/// array's values are written inside its element; in a binary file the element only
/// gives the offset of the array's block in the raw appended data, and the blocks are
/// written after </UnstructuredGrid> by writeAppendedData().
class ArrayOutput {
public:
  ArrayOutput(std::ostream &out, VtuEncoding encoding) : out_(&out), encoding_(encoding) {}

  /// Writes a <DataArray> of `tupleCount` tuples of `components` numbers each, where
  /// the number at position i (tuple i / components) is `valueAt(i)`, of type `Value`.
  /// `attributes` are the element's attributes other than its format.
  template <typename Value, typename ValueAt>
  void writeNumbers(const std::string &attributes, std::size_t tupleCount, std::size_t components,
                    const ValueAt &valueAt) {
    if (encoding_ == VtuEncoding::Ascii) {
      writeArray(
          *out_, DATA_ARRAY_INDENT, "DataArray", attributes, tupleCount, [&](std::size_t tuple) {
            std::string_view separator;
            for (std::size_t component = 0; component < components; ++component) {
              *out_ << separator << asciiText(Value{valueAt((tuple * components) + component)});
              separator = " ";
            }
          });
      return;
    }
    const std::size_t count = tupleCount * components;
    declareAppended(DATA_ARRAY_INDENT, "DataArray", attributes, count * sizeof(Value),
                    [this, count, valueAt] {
                      for (std::size_t index = 0; index < count; ++index) {
                        writeBytes(Value{valueAt(index)});
                      }
                    });
  }

  /// Writes a VTK String array holding the strings, each ending in a 0 byte (D-103):
  /// in ASCII, one string per line as its byte values 0-255; in binary, the bytes themselves.
  void writeStrings(std::size_t indent, std::string_view element, const std::string &attributes,
                    std::vector<std::string_view> strings) {
    if (encoding_ == VtuEncoding::Ascii) {
      writeArray(*out_, indent, element, attributes, strings.size(), [&](std::size_t tuple) {
        for (const char character : strings[tuple]) {
          *out_ << static_cast<unsigned>(static_cast<unsigned char>(character)) << ' ';
        }
        *out_ << '0';
      });
      return;
    }
    std::uint64_t byteCount = 0;
    for (const std::string_view string : strings) {
      byteCount += string.size() + 1;
    }
    declareAppended(indent, element, attributes, byteCount, [this, strings = std::move(strings)] {
      for (const std::string_view string : strings) {
        out_->write(string.data(), static_cast<std::streamsize>(string.size()));
        out_->put('\0');
      }
    });
  }

  /// Writes the raw appended data of a binary file: each array's block in the order
  /// the arrays were written. Writes nothing for an ASCII file.
  void writeAppendedData() {
    if (encoding_ == VtuEncoding::Ascii) {
      return;
    }
    *out_ << "  <AppendedData encoding=\"raw\">\n   _";
    for (const auto &block : blocks_) {
      block();
    }
    *out_ << "\n  </AppendedData>\n";
  }

private:
  /// A value as ASCII text: doubles in their shortest exact form (D-106), integers in decimal.
  template <typename Value> static std::string asciiText(Value value) {
    if constexpr (std::is_floating_point_v<Value>) {
      return detail::shortestText(value);
    } else {
      return std::to_string(value);
    }
  }

  /// Writes a value's bytes in memory order: little-endian (see the static_assert above).
  template <typename Value> void writeBytes(Value value) {
    const auto bytes = std::bit_cast<std::array<char, sizeof(Value)>>(value);
    out_->write(bytes.data(), bytes.size());
  }

  /// Writes the element of an appended array with its offset, and queues its block:
  /// its byte count as a UInt64 (D-73), then the bytes `writeContent` writes.
  void declareAppended(std::size_t indent, std::string_view element, const std::string &attributes,
                       std::uint64_t byteCount, std::function<void()> writeContent) {
    *out_ << std::string(indent, ' ') << '<' << element << ' ' << attributes
          << R"( format="appended" offset=")" << nextOffset_ << "\"/>\n";
    nextOffset_ += sizeof(byteCount) + byteCount;
    blocks_.emplace_back([this, byteCount, writeContent = std::move(writeContent)] {
      writeBytes(byteCount);
      writeContent();
    });
  }

  std::ostream *out_; ///< The file; never null.
  VtuEncoding encoding_;
  std::uint64_t nextOffset_ = 0;              ///< Where the next block starts in the data.
  std::vector<std::function<void()>> blocks_; ///< Writes each block, in array order.
};

/// Writes the names of the volume regions as `region_names` (D-103).
void writeRegionNames(std::ostream &out, ArrayOutput &arrays, const TetrahedralMesh &mesh) {
  constexpr std::size_t FIELD_DATA_ARRAY_INDENT = 6;
  std::vector<std::string_view> names = volumeNames(mesh);
  const std::string attributes =
      R"(type="String" Name="region_names" NumberOfTuples=")" + std::to_string(names.size()) + "\"";
  out << "    <FieldData>\n";
  arrays.writeStrings(FIELD_DATA_ARRAY_INDENT, "Array", attributes, std::move(names));
  out << "    </FieldData>\n";
}

/// Writes the fields at one location as Float64 data arrays, in list order.
void writeFields(ArrayOutput &arrays, std::span<const VtuField> fields, FieldLocation location) {
  for (const VtuField &field : fields) {
    if (field.location != location) {
      continue;
    }
    const auto components = static_cast<std::size_t>(field.components);
    const std::span<const double> values = field.values;
    arrays.writeNumbers<double>(R"(type="Float64" Name=")" + xmlEscaped(field.name) +
                                    R"(" NumberOfComponents=")" + std::to_string(components) + "\"",
                                values.size() / components, components,
                                [values](std::size_t index) { return values[index]; });
  }
}

/// Writes the point data: the point fields.
void writePointData(std::ostream &out, ArrayOutput &arrays, std::span<const VtuField> fields) {
  out << "      <PointData>\n";
  writeFields(arrays, fields, FieldLocation::Point);
  out << "      </PointData>\n";
}

/// Writes the cell data: each tetrahedron's volume region number (D-103), then the cell fields.
void writeCellData(std::ostream &out, ArrayOutput &arrays, const TetrahedralMesh &mesh,
                   std::span<const VtuField> fields) {
  const std::vector<std::uint32_t> numbers = volumeNumbers(mesh);
  const std::span<const Tetrahedron> tetrahedra = mesh.tetrahedra();
  out << "      <CellData>\n";
  arrays.writeNumbers<std::uint32_t>(
      R"(type="UInt32" Name=")" + std::string(detail::VTU_REGION_ARRAY_NAME) + "\"",
      tetrahedra.size(), 1,
      [numbers, tetrahedra](std::size_t cell) { return numbers[tetrahedra[cell].region]; });
  writeFields(arrays, fields, FieldLocation::Cell);
  out << "      </CellData>\n";
}

/// Writes the node coordinates, in metres.
void writePoints(std::ostream &out, ArrayOutput &arrays, const TetrahedralMesh &mesh) {
  constexpr std::size_t COMPONENTS = 3;
  const std::span<const Vector3> nodes = mesh.nodes();
  out << "      <Points>\n";
  arrays.writeNumbers<double>(R"(type="Float64" NumberOfComponents="3")", nodes.size(), COMPONENTS,
                              [nodes](std::size_t index) {
                                const Vector3 &node = nodes[index / COMPONENTS];
                                return std::array{node.x, node.y, node.z}.at(index % COMPONENTS);
                              });
  out << "      </Points>\n";
}

/// Writes the cells: every tetrahedron's nodes, where each one's nodes end, and its type.
void writeCells(std::ostream &out, ArrayOutput &arrays, const TetrahedralMesh &mesh) {
  const std::span<const Tetrahedron> tetrahedra = mesh.tetrahedra();
  out << "      <Cells>\n";
  arrays.writeNumbers<std::int64_t>(R"(type="Int64" Name="connectivity")", tetrahedra.size(),
                                    NODES_PER_TETRAHEDRON, [tetrahedra](std::size_t index) {
                                      return tetrahedra[index / NODES_PER_TETRAHEDRON].nodes.at(
                                          index % NODES_PER_TETRAHEDRON);
                                    });
  arrays.writeNumbers<std::int64_t>(
      R"(type="Int64" Name="offsets")", tetrahedra.size(), 1, [](std::size_t cell) {
        return static_cast<std::int64_t>((cell + 1) * NODES_PER_TETRAHEDRON);
      });
  arrays.writeNumbers<std::uint8_t>(R"(type="UInt8" Name="types")", tetrahedra.size(), 1,
                                    [](std::size_t /*cell*/) { return VTK_TETRA; });
  out << "      </Cells>\n";
}

} // namespace

void writeVtu(const std::filesystem::path &path, const TetrahedralMesh &mesh,
              std::span<const VtuField> fields, VtuEncoding encoding) {
  detail::checkVtuArguments(path, mesh, fields);
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    rejectFile("open", path);
  }
  out << "<?xml version=\"1.0\"?>\n"
         "<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" byte_order=\"LittleEndian\" "
         "header_type=\"UInt64\">\n"
         "  <UnstructuredGrid>\n";
  ArrayOutput arrays(out, encoding);
  writeRegionNames(out, arrays, mesh);
  out << "    <Piece NumberOfPoints=\"" << mesh.nodes().size() << "\" NumberOfCells=\""
      << mesh.tetrahedra().size() << "\">\n";
  writePointData(out, arrays, fields);
  writeCellData(out, arrays, mesh, fields);
  writePoints(out, arrays, mesh);
  writeCells(out, arrays, mesh);
  out << "    </Piece>\n"
         "  </UnstructuredGrid>\n";
  arrays.writeAppendedData();
  out << "</VTKFile>\n";
  out.close();
  if (!out) {
    rejectFile("write", path);
  }
}

} // namespace ets
