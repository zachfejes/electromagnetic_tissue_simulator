#pragma once

// Internal: the charge on each fixed-potential surface of an electrostatic solution.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <map>
#include <string>

namespace ets::detail {

// The charge on each FixedPotential surface in `conditions`, in C, by name.
std::map<std::string, double>
surfaceCharges(const TetrahedralMesh &mesh,
               const std::map<std::string, SurfaceCondition> &conditions,
               const ElectrostaticSolution &solution);

} // namespace ets::detail
