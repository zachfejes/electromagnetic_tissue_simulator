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

double norm(const Vector3 &vector) {
  return std::sqrt((vector.x * vector.x) + (vector.y * vector.y) + (vector.z * vector.z));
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
    const double distance = norm(offset);
    if (distance == 0.0) {
      throw std::invalid_argument(
          "projectOntoSphere: the centre has no direction to project along");
    }
    const double scale = radius / distance;
    return Vector3{centre.x + (scale * offset.x), centre.y + (scale * offset.y),
                   centre.z + (scale * offset.z)};
  };
}

SurfaceProjection projectOntoCylinder(const Vector3 &axisPoint, const Vector3 &axisDirection,
                                      double radius) {
  if (!isFinite(axisPoint)) {
    throw std::invalid_argument("projectOntoCylinder: the axis point must be finite");
  }
  const double length = norm(axisDirection);
  if (!(std::isfinite(length) && length > 0.0)) {
    throw std::invalid_argument("projectOntoCylinder: the axis direction must be finite and "
                                "non-zero");
  }
  if (!(std::isfinite(radius) && radius > 0.0)) {
    throw std::invalid_argument(
        "projectOntoCylinder: the radius must be positive and finite, not " +
        std::to_string(radius));
  }
  const Vector3 axis{axisDirection.x / length, axisDirection.y / length, axisDirection.z / length};
  return [axisPoint, axis, radius](const Vector3 &point) {
    const Vector3 offset{point.x - axisPoint.x, point.y - axisPoint.y, point.z - axisPoint.z};
    const double along = (offset.x * axis.x) + (offset.y * axis.y) + (offset.z * axis.z);
    const Vector3 radial{offset.x - (along * axis.x), offset.y - (along * axis.y),
                         offset.z - (along * axis.z)};
    const double distance = norm(radial);
    if (distance == 0.0) {
      throw std::invalid_argument(
          "projectOntoCylinder: a point on the axis has no direction to project along");
    }
    const double scale = radius / distance;
    return Vector3{axisPoint.x + (along * axis.x) + (scale * radial.x),
                   axisPoint.y + (along * axis.y) + (scale * radial.y),
                   axisPoint.z + (along * axis.z) + (scale * radial.z)};
  };
}

} // namespace ets::test
