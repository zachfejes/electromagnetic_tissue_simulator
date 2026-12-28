#include "ets/solvers/CapacitanceMatrix.hpp"

#include "ElectrostaticTestMeshes.hpp"
#include "ets/core/BoxMeshSpec.hpp"
#include "ets/core/InvalidArgumentError.hpp"
#include "ets/core/ScenarioMismatchError.hpp"
#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/PhysicalConstants.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/ElectrostaticSolver.hpp"
#include "ets/solvers/FixedPotential.hpp"
#include "ets/solvers/Natural.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {

using ets::BoxMeshSpec;
using ets::CapacitanceMatrix;
using ets::ElectrostaticSolution;
using ets::FixedPotential;
using ets::InvalidArgumentError;
using ets::MaterialAssignment;
using ets::Natural;
using ets::ScenarioMismatchError;
using ets::SurfaceCondition;
using ets::TetrahedralMesh;
using ets::test::dielectric;
using ets::test::rotatedDiagonal;
using ets::test::rotation;
using ets::test::STATIC_POINT;
using ets::test::TILT_ANGLE;
using ets::test::TILT_AXIS;
using ets::test::tiltedBox;
using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::StrEq;
using ::testing::ThrowsMessage;

// The largest acceptable relative difference between a computed capacitance and an exact one that
// first-order elements represent exactly. Each entry is a surface charge from a 1 V solve, so it
// carries the charges' rounding error (EXACT_CHARGE_TOLERANCE in ElectrostaticSolverTest.cpp,
// measured at most 3.4 × 10⁻¹⁶). The largest difference measured here is 1.0 × 10⁻¹⁵ of C.
constexpr double EXACT_CAPACITANCE_TOLERANCE = 1e-12;

// The tilted parallel-plate capacitor of ElectrostaticSolverTest's charge tests: plate area
// A = 4 mm × 5 mm, gap L = 3 mm, εᵣ with principal value εₙₙ = 5 along the plate normal, and
// natural sides, so C = ε₀ εₙₙ A / L exactly: the field is uniform, E = V / L along the normal n,
// the plate's charge is Q = D · n A = ε₀ εₙₙ (V / L) A, and C = Q / V.
const double PLATE_CAPACITANCE = ets::VACUUM_PERMITTIVITY * 5.0 * (0.004 * 0.005) / 0.003; // F

MaterialAssignment plateMaterials(const TetrahedralMesh &mesh) {
  return {mesh,
          {dielectric("slab", rotatedDiagonal(rotation(TILT_AXIS, TILT_ANGLE), {2.0, 3.0, 5.0}))}};
}

TEST(CapacitanceMatrix, GivesTheMatrixOfAParallelPlateCapacitorInTerminalOrder) {
  // Both plates are terminals and nothing else is fixed, so each column sums to zero: driving one
  // plate at 1 V puts C on it and −C on the other. The terminals are listed out of alphabetical
  // order, so rows sorted by name would show.
  const TetrahedralMesh mesh = tiltedBox();
  const std::vector<std::string> terminals{"zmax", "zmin"};

  const CapacitanceMatrix matrix = ets::capacitanceMatrix(
      mesh, plateMaterials(mesh), STATIC_POINT, terminals,
      {{"xmin", Natural{}}, {"xmax", Natural{}}, {"ymin", Natural{}}, {"ymax", Natural{}}});

  const double c = PLATE_CAPACITANCE;
  const double tolerance = EXACT_CAPACITANCE_TOLERANCE * c;
  EXPECT_THAT(matrix.terminals, ElementsAre("zmax", "zmin"));
  ASSERT_EQ(matrix.entries.size(), 4U);
  EXPECT_NEAR(matrix.entries[0], c, tolerance);
  EXPECT_NEAR(matrix.entries[1], -c, tolerance);
  EXPECT_NEAR(matrix.entries[2], -c, tolerance);
  EXPECT_NEAR(matrix.entries[3], c, tolerance);
}

TEST(CapacitanceMatrix, TreatsOtherFixedSurfacesAsTheGroundedReferenceWithNoRow) {
  // Only the bottom plate is a terminal; the top plate is a 0 V reference surface, so the matrix
  // is 1 × 1 and holds the plates' capacitance.
  const TetrahedralMesh mesh = tiltedBox();
  const std::vector<std::string> terminals{"zmin"};

  const CapacitanceMatrix matrix =
      ets::capacitanceMatrix(mesh, plateMaterials(mesh), STATIC_POINT, terminals,
                             {{"zmax", FixedPotential{.voltage = 0.0}},
                              {"xmin", Natural{}},
                              {"xmax", Natural{}},
                              {"ymin", Natural{}},
                              {"ymax", Natural{}}});

  EXPECT_THAT(matrix.terminals, ElementsAre("zmin"));
  ASSERT_EQ(matrix.entries.size(), 1U);
  EXPECT_NEAR(matrix.entries[0], PLATE_CAPACITANCE,
              EXACT_CAPACITANCE_TOLERANCE * PLATE_CAPACITANCE);
}

class CapacitanceMatrixReferenceVoltage : public ::testing::TestWithParam<double> {};

TEST_P(CapacitanceMatrixReferenceVoltage, RejectsAReferenceSurfaceThatIsNotAtZeroVolts) {
  // The reference is 0 V by definition (D-141); a caller who gives it another voltage has
  // misunderstood what the matrix means, so this fails loudly instead of ignoring the voltage.
  // Positive, negative, tiny and NaN voltages are all rejected.
  const double voltage = GetParam();
  const TetrahedralMesh mesh = tiltedBox();
  const std::vector<std::string> terminals{"zmin"};

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::capacitanceMatrix(mesh, plateMaterials(mesh), STATIC_POINT,
                                                 terminals,
                                                 {{"zmax", FixedPotential{.voltage = voltage}},
                                                  {"xmin", Natural{}},
                                                  {"xmax", Natural{}},
                                                  {"ymin", Natural{}},
                                                  {"ymax", Natural{}}}));
      },
      ThrowsMessage<InvalidArgumentError>(
          StrEq(std::format("capacitanceMatrix: reference surface \"zmax\" must be at 0 V, got {} "
                            "V; every fixed-potential surface that is not a terminal is the 0 V "
                            "reference",
                            voltage))));
}

INSTANTIATE_TEST_SUITE_P(NonZeroVoltages, CapacitanceMatrixReferenceVoltage,
                         ::testing::Values(5.0, -2.0, 1e-300,
                                           std::numeric_limits<double>::quiet_NaN()));

// The largest acceptable difference between a charge or energy from a direct solve and the same
// quantity from the capacitance matrix, relative to its largest magnitude. Both come from solves
// with the same matrix, so they differ only by rounding in the solve and in the sums. The largest
// difference measured is 9.7 × 10⁻¹⁶ (energy); symmetry and column sums agree to 6.2 × 10⁻¹⁶ of
// the largest entry.
constexpr double SUPERPOSITION_TOLERANCE = 1e-12;

// A parallel-plate capacitor, 2 mm thick with a 4 mm × 4 mm cross-section of 4 × 4 cells and
// perturbed interior nodes, whose top plate is split along x into three surfaces: "topLeft"
// (the first 1 mm), "gap" (the middle 2 mm) and "topRight" (the last 1 mm). topLeft and topRight
// share no node, so they can be at different voltages; the sides are natural. The mesh is then
// rotated so no face is parallel to a coordinate plane.
TetrahedralMesh threeTerminalMesh() {
  const TetrahedralMesh plates = ets::test::plateMesh(BoxMeshSpec{
      .minCorner = {0.0, 0.0, 0.0},
      .layerAxis = ets::Axis::Z,
      .layers = {{.name = "slab", .thickness = 0.002, .cells = 2}},
      .crossSectionSize = {0.004, 0.004},
      .crossSectionCells = {4, 4},
      .transform = std::nullopt,
      .perturbation = ets::BoxPerturbation{.fraction = 0.2, .seed = 13},
  });
  const TetrahedralMesh split = ets::test::withSplitSurface(
      ets::test::withSplitSurface(plates, "zmax", 0.001, "topLeft", "rest"), "rest", 0.003, "gap",
      "topRight");
  return ets::test::rotatedMesh(split, rotation(TILT_AXIS, TILT_ANGLE));
}

// A permittivity whose principal axes are tilted away from the plate normal, so the field between
// the terminals is far from uniform.
MaterialAssignment bendingMaterials(const TetrahedralMesh &mesh) {
  return {mesh,
          {dielectric("slab", rotatedDiagonal(rotation({1.0, 0.0, 0.0}, 0.5), {2.0, 7.0, 3.0}))}};
}

TEST(CapacitanceMatrix, GivesTheChargesAndEnergyOfASolveAtArbitraryVoltages) {
  // Superposition (D-141): the matrix comes from 1 V solves, one terminal at a time, but must give
  // the charges Q = C V and the energy W = ½ Vᵀ C V of a solve that drives every terminal at
  // once, at voltages that are not 1 V, of both signs. The terminals are listed out of
  // alphabetical order.
  const TetrahedralMesh mesh = threeTerminalMesh();
  const MaterialAssignment materials = bendingMaterials(mesh);
  const std::vector<std::string> terminals{"topRight", "zmin", "topLeft"};
  const std::vector<double> voltages{2.5, -0.7, 1.3}; // V, in terminal order

  const CapacitanceMatrix matrix =
      ets::capacitanceMatrix(mesh, materials, STATIC_POINT, terminals, {{"gap", Natural{}}});
  const ElectrostaticSolution solution =
      ets::solveElectrostatics(mesh, materials, STATIC_POINT,
                               {{"topRight", FixedPotential{.voltage = voltages[0]}},
                                {"zmin", FixedPotential{.voltage = voltages[1]}},
                                {"topLeft", FixedPotential{.voltage = voltages[2]}},
                                {"gap", Natural{}}});

  double largestCharge = 0.0;
  for (const auto &[surface, charge] : solution.surfaceCharges) {
    largestCharge = std::max(largestCharge, std::abs(charge));
  }
  double energy = 0.0;
  for (std::size_t i = 0; i < 3; ++i) {
    double charge = 0.0;
    for (std::size_t j = 0; j < 3; ++j) {
      charge += matrix.at(i, j) * voltages[j];
    }
    EXPECT_NEAR(solution.surfaceCharges.at(terminals[i]), charge,
                SUPERPOSITION_TOLERANCE * largestCharge)
        << terminals[i];
    energy += 0.5 * voltages[i] * charge;
  }
  EXPECT_NEAR(solution.energy, energy, SUPERPOSITION_TOLERANCE * solution.energy);
}

TEST(CapacitanceMatrix, GivesASymmetricMatrixWithPositiveDiagonalAndNegativeCoupling) {
  // Properties every Maxwell capacitance matrix has (its coefficients are defined in Jackson,
  // Classical Electrodynamics, 3rd ed., §1.11, eq. 1.61): it is symmetric; a terminal driven
  // positive carries positive charge (C_ii > 0) and induces negative charge on every other
  // terminal (C_ij < 0). Why, with φ_j the potential when terminal j is at 1 V and the rest at
  // 0 V: C_ij = ∫ ε₀εᵣ ∇φ_i · ∇φ_j dV (Green's identity, the charge being the flux of D), which
  // is symmetric in i and j because εᵣ is, and positive for i = j; and φ_j lies between 0 and 1
  // (the maximum principle), so at terminal i, where φ_j is at its minimum 0, D points out of
  // the dielectric into the terminal and its charge is negative. Here no surface is a grounded
  // reference, so every flux line ends on a terminal and each column sums to zero. Each column
  // comes from its own solve, so symmetry is a check on the solves, not a property of the
  // construction.
  const TetrahedralMesh mesh = threeTerminalMesh();
  const std::vector<std::string> terminals{"topRight", "zmin", "topLeft"};

  const CapacitanceMatrix matrix = ets::capacitanceMatrix(
      mesh, bendingMaterials(mesh), STATIC_POINT, terminals, {{"gap", Natural{}}});

  const double scale = matrix.at(1, 1); // the largest entry: zmin faces both top terminals
  for (std::size_t i = 0; i < 3; ++i) {
    double columnSum = 0.0;
    for (std::size_t j = 0; j < 3; ++j) {
      EXPECT_NEAR(matrix.at(i, j), matrix.at(j, i), SUPERPOSITION_TOLERANCE * scale)
          << i << ", " << j;
      if (i == j) {
        EXPECT_GT(matrix.at(i, j), 0.0) << i;
      } else {
        EXPECT_LT(matrix.at(i, j), 0.0) << i << ", " << j;
      }
      columnSum += matrix.at(j, i);
    }
    EXPECT_NEAR(columnSum, 0.0, SUPERPOSITION_TOLERANCE * scale) << "column " << i;
  }
}

// The natural side faces of tiltedBox.
std::map<std::string, SurfaceCondition> naturalSides() {
  return {{"xmin", Natural{}}, {"xmax", Natural{}}, {"ymin", Natural{}}, {"ymax", Natural{}}};
}

// The message of the InvalidArgumentError that capacitanceMatrix throws for `terminals` and
// `otherConditions` on tiltedBox.
template <typename Matcher>
void expectRejected(const std::vector<std::string> &terminals,
                    const std::map<std::string, SurfaceCondition> &otherConditions,
                    const Matcher &message) {
  const TetrahedralMesh mesh = tiltedBox();
  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::capacitanceMatrix(mesh, plateMaterials(mesh), STATIC_POINT,
                                                 terminals, otherConditions));
      },
      ThrowsMessage<InvalidArgumentError>(message));
}

TEST(CapacitanceMatrixValidation, RejectsAnEmptyListOfTerminals) {
  std::map<std::string, SurfaceCondition> others = naturalSides();
  others["zmin"] = FixedPotential{.voltage = 0.0};
  others["zmax"] = FixedPotential{.voltage = 0.0};

  expectRejected({}, others, StrEq("capacitanceMatrix: at least one terminal is needed"));
}

TEST(CapacitanceMatrixValidation, RejectsATerminalListedTwice) {
  expectRejected({"zmin", "zmax", "zmin"}, naturalSides(),
                 StrEq("capacitanceMatrix: terminal \"zmin\" is listed more than once"));
}

TEST(CapacitanceMatrixValidation, RejectsATerminalThatAlsoHasAnotherCondition) {
  std::map<std::string, SurfaceCondition> others = naturalSides();
  others["zmax"] = Natural{};

  expectRejected({"zmin", "zmax"}, others,
                 StrEq("capacitanceMatrix: terminal \"zmax\" also has a condition in "
                       "otherConditions; a terminal's condition is set by capacitanceMatrix"));
}

TEST(CapacitanceMatrixValidation, ReportsATerminalThatNamesNoSurfaceRegion) {
  // The terminals and the other conditions together must name exactly the mesh's surface regions,
  // as for solveElectrostatics (D-140); a misspelt terminal is reported with the surface left out.
  const TetrahedralMesh mesh = tiltedBox();
  const std::vector<std::string> terminals{"zmin", "Zmax"};

  EXPECT_THAT(
      [&] {
        static_cast<void>(ets::capacitanceMatrix(mesh, plateMaterials(mesh), STATIC_POINT,
                                                 terminals, naturalSides()));
      },
      ThrowsMessage<ScenarioMismatchError>(AllOf(HasSubstr("Zmax"), HasSubstr("zmax"))));
}

// A 3 × 3 matrix built by hand, with every entry different so that a transposed or shifted
// lookup would show: C_ij = 10 i + j + 1 pF, for terminals a, b, c.
CapacitanceMatrix handMadeMatrix() {
  return {.terminals = {"a", "b", "c"},
          .entries = {1e-12, 2e-12, 3e-12, 11e-12, 12e-12, 13e-12, 21e-12, 22e-12, 23e-12}};
}

TEST(CapacitanceMatrix, GivesAnEntryByRowAndColumnIndex) {
  const CapacitanceMatrix matrix = handMadeMatrix();

  EXPECT_EQ(matrix.at(0, 0), 1e-12);
  EXPECT_EQ(matrix.at(1, 2), 13e-12);
  EXPECT_EQ(matrix.at(2, 1), 22e-12);
  EXPECT_EQ(matrix.at(2, 2), 23e-12);
}

TEST(CapacitanceMatrix, GivesAnEntryByRowAndColumnTerminalName) {
  const CapacitanceMatrix matrix = handMadeMatrix();

  EXPECT_EQ(matrix.at("a", "a"), 1e-12);
  EXPECT_EQ(matrix.at("b", "c"), 13e-12);
  EXPECT_EQ(matrix.at("c", "b"), 22e-12);
}

// The row and column checks are tested separately: with the row check broken, at(3, 0) reads past
// the end of the entries and aborts the process, which would hide a broken column check.
TEST(CapacitanceMatrix, RejectsARowIndexOutOfRange) {
  const CapacitanceMatrix matrix = handMadeMatrix();

  EXPECT_THAT([&] { static_cast<void>(matrix.at(3, 0)); },
              ThrowsMessage<InvalidArgumentError>(
                  StrEq("CapacitanceMatrix::at: row 3 is out of range for 3 terminals")));
}

TEST(CapacitanceMatrix, RejectsAColumnIndexOutOfRange) {
  const CapacitanceMatrix matrix = handMadeMatrix();

  EXPECT_THAT([&] { static_cast<void>(matrix.at(0, 3)); },
              ThrowsMessage<InvalidArgumentError>(
                  StrEq("CapacitanceMatrix::at: column 3 is out of range for 3 terminals")));
}

TEST(CapacitanceMatrix, RejectsANameThatIsNoTerminal) {
  const CapacitanceMatrix matrix = handMadeMatrix();

  EXPECT_THAT([&] { static_cast<void>(matrix.at("d", "a")); },
              ThrowsMessage<InvalidArgumentError>(
                  StrEq("CapacitanceMatrix::at: no terminal is named \"d\" (terminals: a, b, c)")));
  EXPECT_THAT([&] { static_cast<void>(matrix.at("a", "A")); },
              ThrowsMessage<InvalidArgumentError>(
                  StrEq("CapacitanceMatrix::at: no terminal is named \"A\" (terminals: a, b, c)")));
}

TEST(CapacitanceMatrix, RejectsALookupWhenTheEntriesDoNotMatchTheTerminals) {
  // The members are public, so a matrix built by hand can be inconsistent; reading it must fail
  // loudly instead of reading outside the entries.
  CapacitanceMatrix matrix = handMadeMatrix();
  matrix.entries.pop_back();

  EXPECT_THAT([&] { static_cast<void>(matrix.at(0, 0)); },
              ThrowsMessage<InvalidArgumentError>(
                  StrEq("CapacitanceMatrix::at: 3 terminals need 9 entries, got 8")));
}

} // namespace
