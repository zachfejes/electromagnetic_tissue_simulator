#include "ets/core/VtuWriter.hpp"

#include "ets/core/MeshIndex.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Tetrahedron.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <span>

namespace ets {
namespace {

constexpr std::size_t NODES_PER_TETRAHEDRON = 4;
constexpr int VTK_TETRA = 10; ///< VTK's cell type code for a 4-node tetrahedron.

} // namespace

void writeVtu(const std::filesystem::path &path, const TetrahedralMesh &mesh,
              std::span<const VtuField> /*fields*/, VtuEncoding /*encoding*/) {
  std::ofstream out(path);
  out << "<?xml version=\"1.0\"?>\n<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" "
         "byte_order=\"LittleEndian\" header_type=\"UInt64\"><UnstructuredGrid><Piece "
         "NumberOfPoints=\""
      << mesh.nodes().size() << "\" NumberOfCells=\"" << mesh.tetrahedra().size()
      << "\"><Points><DataArray type=\"Float64\" NumberOfComponents=\"3\">";
  for (const Vector3 &node : mesh.nodes()) {
    out << node.x << ' ' << node.y << ' ' << node.z << ' ';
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
}

} // namespace ets
