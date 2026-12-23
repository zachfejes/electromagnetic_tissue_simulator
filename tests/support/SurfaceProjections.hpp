#pragma once

// Projections onto exact surfaces, for careful nesting (D-163): each maps a point onto the
// surface along the surface's normal through it.

#include "NestedRefinement.hpp"

#include "ets/core/Vector3.hpp"

namespace ets::test {

/// The projection onto a sphere,
/// @f$ P(\mathbf x) = \mathbf c + r\,(\mathbf x-\mathbf c)/|\mathbf x-\mathbf c| @f$: the point
/// moves along its ray from the centre to the sphere. Calling the projection with the centre
/// itself throws `std::invalid_argument`, since no direction is defined there.
/// @param centre The sphere's centre @f$ \mathbf c @f$, in m.
/// @param radius The sphere's radius @f$ r @f$, in m.
/// @throws std::invalid_argument unless the centre is finite and the radius positive and finite.
SurfaceProjection projectOntoSphere(const Vector3 &centre, double radius);

/// The projection onto an infinite circular cylinder. With @f$ \hat{\mathbf n} @f$ the unit axis,
/// @f$ \mathbf d = \mathbf x - \mathbf a @f$ and @f$ \mathbf d_\perp = \mathbf d - (\mathbf d
/// \cdot\hat{\mathbf n})\hat{\mathbf n} @f$,
/// @f$ P(\mathbf x) = \mathbf a + (\mathbf d\cdot\hat{\mathbf n})\hat{\mathbf n}
/// + r\,\mathbf d_\perp/|\mathbf d_\perp| @f$: the point keeps its position along the axis and
/// moves at right angles to it onto the cylinder. Calling the projection with a point on the
/// axis throws `std::invalid_argument`, since no direction is defined there.
/// @param axisPoint A point @f$ \mathbf a @f$ on the axis, in m.
/// @param axisDirection The axis direction, of any non-zero length (m); it is normalised.
/// @param radius The cylinder's radius @f$ r @f$, in m.
/// @throws std::invalid_argument unless the axis point is finite, the axis direction finite and
///   non-zero, and the radius positive and finite.
SurfaceProjection projectOntoCylinder(const Vector3 &axisPoint, const Vector3 &axisDirection,
                                      double radius);

} // namespace ets::test
