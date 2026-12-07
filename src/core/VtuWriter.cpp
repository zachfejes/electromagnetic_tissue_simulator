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

void writeVtu(const std::filesystem::path &path, const TetrahedralMesh &mesh,
              std::span<const VtuField> /*fields*/, VtuEncoding /*encoding*/) {
  std::ofstream out(path);
  out << "<VTKFile><UnstructuredGrid><Piece><Points>"
         "<DataArray type=\"Float64\" NumberOfComponents=\"3\">";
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
    out << cell * 4 << ' ';
  }
  out << "</DataArray></Cells></Piece></UnstructuredGrid></VTKFile>\n";
}

} // namespace ets
