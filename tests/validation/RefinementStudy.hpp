#pragma once

// What every refinement study shares (D-160, D-163, D-164): the errors measured on each level,
// the levels themselves, refined from one coarse mesh by careful nesting, and their observed
// orders.

#include "NestedRefinement.hpp"

#include "ets/core/TetrahedralMesh.hpp"

#include <functional>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace ets::test {

/// Refinements of the coarse mesh in each study: four meshes, the fewest D-164 allows.
constexpr int REFINEMENTS = 3;
/// The theoretical order 2 less 5% (D-164): the potential's and the capacitance's lower bound.
constexpr double SECOND_ORDER_LOWER_BOUND = 1.9;
/// The theoretical order 2 plus 5% (D-164).
constexpr double SECOND_ORDER_UPPER_BOUND = 2.1;
/// The theoretical order 1 less 5% (D-164): the field's lower bound.
constexpr double FIRST_ORDER_LOWER_BOUND = 0.95;
/// The theoretical order 1 plus 5% (D-164).
constexpr double FIRST_ORDER_UPPER_BOUND = 1.05;
/// The largest fall allowed from one observed order to the next (D-164).
constexpr double LARGEST_ALLOWED_DROP = 0.03;

/// How far a solution is from the exact one, each error relative to the size of what it measures.
struct Errors {
  double meanElementSize; ///< h = (|Ω_h| / N)^(1/3), in m.
  double potential;       ///< ‖φ_h − φ‖ / ‖φ‖ in L²(Ω_h).
  double field;           ///< ‖E_h − E‖ / ‖E‖ in L²(Ω_h): the energy-norm error.
  double capacitance;     ///< |Q_h / V − C| / C, with Q_h the terminal's charge.
  double nodalPotential;  ///< max_i |φ_i − φ(x_i)| / V.
};

/// The errors on `coarse` and on each of `refinements` levels refined from it by careful nesting
/// (refineNested with `surfaces`), coarsest first; `errorsOn` solves one level and measures it.
/// Prints each level's errors and every measure's observed orders, the nodal error's included,
/// which are reported only.
std::vector<Errors> refinementStudy(TetrahedralMesh coarse, int refinements,
                                    const std::map<std::string, SurfaceProjection> &surfaces,
                                    const std::function<Errors(const TetrahedralMesh &)> &errorsOn);

/// The observed orders of `measure` between successive levels, coarsest pair first.
std::vector<double> ordersOf(std::span<const Errors> levels, double Errors::*measure);

} // namespace ets::test
