#pragma once

// Projections onto exact surfaces, for careful nesting (D-163): each maps a point onto the
// surface along the surface's normal.

#include "NestedRefinement.hpp"

#include "ets/core/Vector3.hpp"

namespace ets::test {

/// The projection onto a sphere.
SurfaceProjection projectOntoSphere(const Vector3 &centre, double radius);

/// The projection onto an infinite circular cylinder.
SurfaceProjection projectOntoCylinder(const Vector3 &axisPoint, const Vector3 &axisDirection,
                                      double radius);

} // namespace ets::test
