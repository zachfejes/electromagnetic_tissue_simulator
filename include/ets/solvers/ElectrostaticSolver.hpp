#pragma once

/// @file
/// @brief The electrostatic solver.

#include "ets/core/TetrahedralMesh.hpp"
#include "ets/physics/MaterialAssignment.hpp"
#include "ets/physics/OperatingPoint.hpp"
#include "ets/solvers/ElectrostaticSolution.hpp"
#include "ets/solvers/SurfaceCondition.hpp"

#include <map>
#include <string>

namespace ets {

/// @brief Solves for the electric potential in a mesh whose surfaces are held at fixed
/// potentials (D-139, D-140).
///
/// In every volume region, conductors included (D-138), with no free charge, the potential
/// @f$ \varphi @f$ (V) satisfies
/// @f[ -\nabla \cdot \left( \varepsilon_0 \varepsilon_r \nabla \varphi \right) = 0, @f]
/// with @f$ \varphi = V_s @f$ on each surface region @f$ s @f$ held at `FixedPotential{V_s}`.
/// The weak form, for every test function @f$ v @f$ that is zero on those surfaces, is
/// @f$ \int \nabla v \cdot (\varepsilon_0 \varepsilon_r \nabla \varphi)\, dV = 0 @f$; on
/// every surface region held at `Natural{}`, and on any part of the mesh boundary that is in no
/// surface region (D-63), it imposes the natural condition: @f$ \mathbf{D} \cdot \mathbf{n} = 0
/// @f$ on the outer boundary and continuity of @f$ \mathbf{D} \cdot \mathbf{n} @f$ across an
/// interior surface. A node on both kinds of surface takes the fixed potential (D-152).
///
/// The code discretises it with first-order (linear) tetrahedra: @f$ \varphi @f$ is linear in
/// each tetrahedron, with the node values as unknowns. Each tetrahedron contributes the element
/// matrix @f$ K_e = V_e\, G_e^{\mathsf T} (\varepsilon_0 \varepsilon_r) G_e @f$, where
/// @f$ V_e @f$ is its volume and the columns of @f$ G_e @f$ are the gradients of its four basis
/// functions, and @f$ \varepsilon_r @f$ is its region's relative permittivity at the operating
/// point (D-138). The nodes on fixed-potential surfaces are removed from the unknowns and their
/// values moved to the right-hand side. The remaining symmetric positive definite system
/// @f$ K \varphi = b @f$ is solved with a sparse LDLᵀ factorisation (D-142). The answer is
/// accepted only if its normwise backward error
/// @f$ \eta = \lVert b - K\varphi \rVert_\infty /
/// (\lVert K \rVert_\infty \lVert \varphi \rVert_\infty + \lVert b \rVert_\infty) @f$
/// is at most @f$ 10^{-10} @f$ (D-144); @f$ \eta = 0 @f$ when the denominator is 0.
///
/// From the potential, the code computes in each tetrahedron the field
/// @f$ \mathbf{E}_e = -\nabla\varphi = -G_e \varphi_e @f$, where @f$ \varphi_e @f$ holds the
/// potentials of its four corners, and the displacement
/// @f$ \mathbf{D}_e = \varepsilon_0 \varepsilon_r \mathbf{E}_e @f$; both are constant over the
/// tetrahedron (D-139). The stored energy is
/// @f$ W = \tfrac12 \int \mathbf{E} \cdot \mathbf{D}\, dV
/// = \tfrac12 \sum_e V_e\, \mathbf{E}_e \cdot \mathbf{D}_e @f$, which equals
/// @f$ \tfrac12 \varphi^{\mathsf T} K \varphi @f$ for the full (unreduced) matrix @f$ K @f$.
///
/// Conductivity and permeability play no part. The input is checked in the order of the
/// `@throws` entries below.
///
/// @param mesh The mesh; coordinates in m.
/// @param materials The material of each volume region, made for `mesh` (the same regions in
/// the same order). Every relative permittivity must be symmetric.
/// @param point The operating point: frequency exactly 0 Hz, and the temperatures (K) at which
/// the materials are evaluated.
/// @param conditions The condition of every surface region of `mesh`, by region name:
/// `FixedPotential` or `Natural`.
/// @return The potential at every node (V), the field (V/m) and displacement (C/m²) in every
/// tetrahedron, and the stored energy (J).
/// @throws InvalidArgumentError if the frequency isn't 0 Hz (NaN included).
/// @throws InvalidArgumentError if `materials` was made for a mesh with different regions,
/// naming the first region that differs.
/// @throws ScenarioMismatchError listing every surface region with no condition, every condition
/// naming no region and every condition naming a volume region (the wrong kind), with the rules
/// of `checkMeshAgainstScenario` (D-92 to D-97).
/// @throws InvalidArgumentError if a voltage isn't finite, naming its surface.
/// @throws InvalidArgumentError if a node lies on two surfaces with different voltages, naming
/// the node, its position and both surfaces with their voltages.
/// @throws InvalidArgumentError if a connected group of volume regions (tetrahedra sharing nodes)
/// touches no fixed-potential surface, naming the group's regions in mesh order: the potential
/// there would be undetermined.
/// @throws InvalidArgumentError from `MaterialAssignment::evaluate` for an invalid temperature or
/// a material evaluated outside its tables.
/// @throws InvalidArgumentError if a region's relative permittivity isn't symmetric, naming the
/// region.
/// @throws SolverError if the factorisation fails or the backward error exceeds its limit, giving
/// the number of unknowns (and the backward error and its limit).
ElectrostaticSolution
solveElectrostatics(const TetrahedralMesh &mesh, const MaterialAssignment &materials,
                    const OperatingPoint &point,
                    const std::map<std::string, SurfaceCondition> &conditions);

} // namespace ets
