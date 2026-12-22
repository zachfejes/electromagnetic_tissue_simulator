#pragma once

/// @file
/// @brief The Maxwell capacitance matrix of a set of terminals.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ets {

/// @brief The Maxwell capacitance matrix of a set of terminals, in F (D-141, D-157).
///
/// It relates the terminals' charges to their voltages, @f$ Q_i = \sum_j C_{ij} V_j @f$, with
/// every other fixed-potential surface at 0 V, and gives the stored energy
/// @f$ W = \tfrac12 \sum_{ij} V_i C_{ij} V_j @f$. It is symmetric, with
/// @f$ C_{ii} > 0 @f$ and @f$ C_{ij} \le 0 @f$ for @f$ i \ne j @f$. The capacitance between two
/// terminals 1 and 2, with any others floating at zero charge, follows from it; for exactly two
/// terminals and no reference, @f$ C = C_{11} = -C_{12} @f$.
///
/// `capacitanceMatrix` returns the entries as computed, without symmetrising them: each column
/// comes from its own solve, so @f$ C_{ij} @f$ and @f$ C_{ji} @f$ agree only to rounding (about
/// @f$ 10^{-15} @f$ relative in the tests), and the difference is a check on the solves.
struct CapacitanceMatrix {
  /// @brief The terminals' surface names; row and column i belong to `terminals[i]`.
  std::vector<std::string> terminals;

  /// @brief The entries @f$ C_{ij} @f$, in F, row by row: @f$ C_{ij} @f$ is at index
  /// @f$ i N + j @f$ for @f$ N @f$ terminals.
  std::vector<double> entries;

  /// @brief The entry @f$ C_{ij} @f$, in F.
  /// @param row The index @f$ i @f$ of the terminal whose charge it gives.
  /// @param column The index @f$ j @f$ of the terminal driven.
  /// @return @f$ C_{ij} @f$, in F.
  /// @throws InvalidArgumentError if `entries` doesn't hold exactly @f$ N^2 @f$ values.
  /// @throws InvalidArgumentError if `row` or `column` is not below @f$ N @f$, naming it.
  [[nodiscard]] double at(std::size_t row, std::size_t column) const;

  /// @brief The entry for two terminals given by name, in F.
  /// @param row The name of the terminal whose charge it gives.
  /// @param column The name of the terminal driven.
  /// @return @f$ C_{ij} @f$, in F.
  /// @throws InvalidArgumentError if a name is not in `terminals` (names are case sensitive),
  /// naming it and listing the terminals.
  /// @throws InvalidArgumentError for the reasons the index overload throws.
  [[nodiscard]] double at(std::string_view row, std::string_view column) const;
};

/// @brief The Maxwell capacitance matrix of `terminals` (D-141, D-157).
///
/// Column @f$ j @f$ comes from one call to `solveElectrostatics` with terminal @f$ j @f$ at
/// @f$ V_j = 1 @f$ V, every other terminal at 0 V, and `otherConditions` as given:
/// @f$ C_{ij} = Q_i / V_j @f$, where @f$ Q_i @f$ is terminal @f$ i @f$'s entry of
/// `ElectrostaticSolution::surfaceCharges` (the reaction charge, D-156). So there are
/// @f$ N @f$ solves for @f$ N @f$ terminals, each with its own backward-error check (D-144). Every
/// `FixedPotential` surface in `otherConditions` is the reference: it must be at 0 V and gets no
/// row. `Natural` surfaces stay natural. If there is no reference, as for two plates with natural
/// sides, every column sums to zero and the matrix is singular, as it should be.
///
/// The input is checked in the order of the `@throws` entries below.
///
/// @param mesh The mesh; coordinates in m.
/// @param materials The material of each volume region, made for `mesh`.
/// @param point The operating point: frequency exactly 0 Hz, and the temperatures (K) at which
/// the materials are evaluated.
/// @param terminals The names of the surface regions that are the terminals, in the order of the
/// matrix's rows and columns. Terminals must share no node with each other or with a reference
/// surface, since such a node would need two voltages at once.
/// @param otherConditions The condition of every surface region that is not a terminal, by name:
/// `FixedPotential` at 0 V (a reference) or `Natural`.
/// @return The matrix, in F, with `terminals` in the order given.
/// @throws InvalidArgumentError if `terminals` is empty.
/// @throws InvalidArgumentError if a terminal is listed twice, or also has a condition in
/// `otherConditions`, naming it.
/// @throws InvalidArgumentError if a `FixedPotential` in `otherConditions` isn't 0 V (NaN
/// included), naming its surface and voltage.
/// @throws InvalidArgumentError, ScenarioMismatchError or SolverError from `solveElectrostatics`,
/// for the terminals at their drive voltages together with `otherConditions`: for example a
/// terminal that names no surface region, or a terminal sharing a node with another terminal.
CapacitanceMatrix capacitanceMatrix(const TetrahedralMesh &mesh,
                                    const MaterialAssignment &materials,
                                    const OperatingPoint &point,
                                    std::span<const std::string> terminals,
                                    const std::map<std::string, SurfaceCondition> &otherConditions);

} // namespace ets
