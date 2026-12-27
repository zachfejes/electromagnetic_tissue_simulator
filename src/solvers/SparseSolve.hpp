#pragma once

// Internal: the sparse linear solver (D-142) and its accuracy check (D-144).

#include <Eigen/SparseCore>

#include <string_view>

namespace ets::detail {

// The largest normwise backward error a solve may have (D-144).
inline constexpr double BACKWARD_ERROR_LIMIT = 1e-10;

// Solves K x = b for a symmetric positive definite sparse K, with Eigen's sparse direct LDLᵀ
// factorisation (SimplicialLDLT), and checks the answer. A factorisation that fails (a zero pivot)
// throws SolverError, its message starting with `caller`.
//
// The check is the normwise backward error (Rigal and Gaches 1967; Higham, Accuracy and Stability
// of Numerical Algorithms, §7.1; both [from memory]), in ∞-norms:
//
//   η = ‖b − K x‖ / (‖K‖ ‖x‖ + ‖b‖),
//
// the smallest relative change to K and b that makes the computed x exact, and 0 when the
// denominator is 0 (b = 0 and x = 0, the exact answer, or no unknowns). Why it is the smallest,
// with r = b − K x and d = ‖K‖ ‖x‖ + ‖b‖: if (K + ΔK) x = b + Δb with ‖ΔK‖ ≤ ε ‖K‖ and
// ‖Δb‖ ≤ ε ‖b‖, then r = ΔK x − Δb, so ‖r‖ ≤ ε d and ε ≥ η; and ε = η is reached by
// ΔK = (‖K‖ / d) r zᵀ and Δb = −(‖b‖ / d) r, with z = ±e_k at the entry k of x of largest
// magnitude (zᵀx = ‖x‖, ‖z‖₁ = 1, so ‖r zᵀ‖ = ‖r‖). It must be at most
// BACKWARD_ERROR_LIMIT; NaN fails too. `caller` starts the message of the SolverError thrown
// otherwise, which gives η, the limit and the number of unknowns.
Eigen::VectorXd solveSymmetricPositiveDefinite(const Eigen::SparseMatrix<double> &matrix,
                                               const Eigen::VectorXd &rightHandSide,
                                               std::string_view caller);

} // namespace ets::detail
