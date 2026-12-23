#include "NestedRefinement.hpp"

#include "ets/core/TetrahedralMesh.hpp"

#include <map>
#include <string>

namespace ets::test {

TetrahedralMesh refineNested(const TetrahedralMesh &mesh,
                             const std::map<std::string, SurfaceProjection> & /*projections*/) {
  return mesh;
}

} // namespace ets::test
