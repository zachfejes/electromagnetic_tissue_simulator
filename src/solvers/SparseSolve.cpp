#include "SparseSolve.hpp"

#include "ets/solvers/SolverError.hpp"

#include <Eigen/SparseCholesky>
#include <Eigen/SparseCore>

#include <cmath>
#include <format>
#include <string_view>

namespace ets::detail {

namespace {

// ‖K‖∞, the largest sum of the absolute values in a row.
double infinityNorm(const Eigen::SparseMatrix<double> &matrix) {
  Eigen::VectorXd rowSums = Eigen::VectorXd::Zero(matrix.rows());
  for (Eigen::Index column = 0; column < matrix.outerSize(); ++column) {
    for (Eigen::SparseMatrix<double>::InnerIterator entry(matrix, column); entry; ++entry) {
      rowSums[entry.row()] += std::abs(entry.value());
    }
  }
  return rowSums.size() == 0 ? 0.0 : rowSums.maxCoeff();
}

// ‖v‖∞, the largest absolute value; 0 for an empty vector.
double infinityNorm(const Eigen::VectorXd &vector) {
  return vector.size() == 0 ? 0.0 : vector.cwiseAbs().maxCoeff();
}

} // namespace

Eigen::VectorXd solveSymmetricPositiveDefinite(const Eigen::SparseMatrix<double> &matrix,
                                               const Eigen::VectorXd &rightHandSide,
                                               std::string_view caller) {
  const Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> factorisation(matrix);
  if (factorisation.info() != Eigen::Success) {
    throw SolverError(
        std::format("{}: the LDLT factorisation failed (a zero pivot), with {} unknowns; the "
                    "matrix is singular "
                    "to working precision, for example because its entries underflowed to 0",
                    caller, matrix.rows()));
  }
  Eigen::VectorXd solution = factorisation.solve(rightHandSide);

  const Eigen::VectorXd residual = rightHandSide - (matrix * solution);
  const double scale =
      (infinityNorm(matrix) * infinityNorm(solution)) + infinityNorm(rightHandSide);
  // A zero scale means b = 0 and x = 0, the exact answer (or no unknowns at all): η is 0.
  const double backwardError = scale == 0.0 ? 0.0 : infinityNorm(residual) / scale;
  if (!(backwardError <= BACKWARD_ERROR_LIMIT)) {
    throw SolverError(std::format(
        "{}: the linear solve is not accurate enough: its backward error {} exceeds the limit {} "
        "(D-144), with {} unknowns; the matrix may be ill-conditioned, or its entries may have "
        "overflowed",
        caller, backwardError, BACKWARD_ERROR_LIMIT, matrix.rows()));
  }
  return solution;
}

} // namespace ets::detail
