#include "ets/solvers/CapacitanceMatrix.hpp"

#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ets {

namespace {

// `names` separated by ", ".
std::string join(const std::vector<std::string> &names) {
  std::string joined;
  for (const std::string &name : names) {
    joined += (joined.empty() ? "" : ", ") + name;
  }
  return joined;
}

} // namespace

double CapacitanceMatrix::at(std::size_t row, std::size_t column) const {
  const std::size_t count = terminals.size();
  if (entries.size() != count * count) {
    throw InvalidArgumentError(
        std::format("CapacitanceMatrix::at: {} terminals need {} entries, got {}", count,
                    count * count, entries.size()));
  }
  for (const auto &[label, index] : {std::pair{"row", row}, std::pair{"column", column}}) {
    if (index >= count) {
      throw InvalidArgumentError(std::format(
          "CapacitanceMatrix::at: {} {} is out of range for {} terminals", label, index, count));
    }
  }
  return entries[(row * count) + column];
}

double CapacitanceMatrix::at(std::string_view row, std::string_view column) const {
  const auto index = [this](std::string_view name) {
    const auto found = std::ranges::find(terminals, name);
    if (found == terminals.end()) {
      throw InvalidArgumentError(
          std::format("CapacitanceMatrix::at: no terminal is named \"{}\" (terminals: {})", name,
                      join(terminals)));
    }
    return static_cast<std::size_t>(found - terminals.begin());
  };
  return at(index(row), index(column));
}

CapacitanceMatrix
capacitanceMatrix(const TetrahedralMesh &mesh, const MaterialAssignment &materials,
                  const OperatingPoint &point, std::span<const std::string> terminals,
                  const std::map<std::string, SurfaceCondition> &otherConditions) {
  if (terminals.empty()) {
    throw InvalidArgumentError("capacitanceMatrix: at least one terminal is needed");
  }
  for (auto terminal = terminals.begin(); terminal != terminals.end(); ++terminal) {
    if (std::find(terminals.begin(), terminal, *terminal) != terminal) {
      throw InvalidArgumentError(
          std::format("capacitanceMatrix: terminal \"{}\" is listed more than once", *terminal));
    }
    if (otherConditions.contains(*terminal)) {
      throw InvalidArgumentError(std::format(
          "capacitanceMatrix: terminal \"{}\" also has a condition in otherConditions; a "
          "terminal's condition is set by capacitanceMatrix",
          *terminal));
    }
  }
  for (const auto &[name, condition] : otherConditions) {
    const auto *fixed = std::get_if<FixedPotential>(&condition);
    if (fixed != nullptr && fixed->voltage != 0.0) {
      throw InvalidArgumentError(
          std::format("capacitanceMatrix: reference surface \"{}\" must be at 0 V, got {} V; every "
                      "fixed-potential surface that is not a terminal is the 0 V reference",
                      name, fixed->voltage));
    }
  }
  const std::size_t count = terminals.size();
  CapacitanceMatrix matrix{.terminals = {terminals.begin(), terminals.end()},
                           .entries = std::vector<double>(count * count, 0.0)};
  for (std::size_t column = 0; column < count; ++column) {
    std::map<std::string, SurfaceCondition> conditions = otherConditions;
    for (std::size_t terminal = 0; terminal < count; ++terminal) {
      conditions[terminals[terminal]] = FixedPotential{.voltage = terminal == column ? 1.0 : 0.0};
    }
    const ElectrostaticSolution solution = solveElectrostatics(mesh, materials, point, conditions);
    for (std::size_t row = 0; row < count; ++row) {
      // The charge on terminal `row` with terminal `column` at 1 V is C_{row,column} × 1 V.
      matrix.entries[(row * count) + column] = solution.surfaceCharges.at(terminals[row]);
    }
  }
  return matrix;
}

} // namespace ets
