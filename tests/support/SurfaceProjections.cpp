#include "SurfaceProjections.hpp"

#include "NestedRefinement.hpp"

#include "ets/core/Vector3.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace ets::test {

namespace {

bool isFinite(const Vector3 &point) {
  return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

} // namespace

SurfaceProjection projectOntoSphere(const Vector3 &centre, double radius) {
  if (!isFinite(centre)) {
    throw std::invalid_argument("projectOntoSphere: the centre must be finite");
  }
  if (!(std::isfinite(radius) && radius > 0.0)) {
    throw std::invalid_argument("projectOntoSphere: the radius must be positive and finite, not " +
                                std::to_string(radius));
  }
  return [centre, radius](const Vector3 &point) {
    const Vector3 offset{point.x - centre.x, point.y - centre.y, point.z - centre.z};
    const double distance =
        std::sqrt((offset.x * offset.x) + (offset.y * offset.y) + (offset.z * offset.z));
    if (distance == 0.0) {
      throw std::invalid_argument(
          "projectOntoSphere: the centre has no direction to project along");
    }
    const double scale = radius / distance;
    return Vector3{centre.x + (scale * offset.x), centre.y + (scale * offset.y),
                   centre.z + (scale * offset.z)};
  };
}

SurfaceProjection projectOntoCylinder(const Vector3 & /*axisPoint*/,
                                      const Vector3 & /*axisDirection*/, double /*radius*/) {
  throw std::logic_error("Not implemented: projectOntoCylinder");
}

} // namespace ets::test
