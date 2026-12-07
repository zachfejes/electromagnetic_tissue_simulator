#include "ets/core/VtuWriter.hpp"

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/core/Vector3.hpp"
#include "ets/core/VtuEncoding.hpp"
#include "ets/core/VtuField.hpp"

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
  out << "</DataArray></Points></Piece></UnstructuredGrid></VTKFile>\n";
}

} // namespace ets
