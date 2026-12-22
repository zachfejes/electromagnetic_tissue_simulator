add_library(ets_core core/BoxMeshGenerator.cpp core/MeshFormatError.cpp core/MeshScenarioCheck.cpp core/MeshValidationError.cpp core/MshReader.cpp core/NameText.cpp core/ScenarioMismatchError.cpp core/TetrahedralMesh.cpp core/Version.cpp core/VtuWriter.cpp core/DoubleText.cpp core/VtuArgumentCheck.cpp)
add_library(ets::core ALIAS ets_core)
set_target_properties(ets_core PROPERTIES EXPORT_NAME core)

target_include_directories(
  ets_core PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_features(ets_core PUBLIC cxx_std_20)
ets_set_compiler_options(ets_core)

configure_file(core/VersionString.hpp.in generated/VersionString.hpp @ONLY)

add_library(ets_physics physics/Material.cpp physics/MaterialAssignment.cpp physics/MaterialProperties.cpp physics/PropertyModel.cpp physics/PropertyTable.cpp physics/Tensor3.cpp)
add_library(ets::physics ALIAS ets_physics)
set_target_properties(ets_physics PROPERTIES EXPORT_NAME physics)

target_include_directories(ets_physics PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                                              $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(ets_physics PUBLIC ets::core)
target_compile_features(ets_physics PUBLIC cxx_std_20)
ets_set_compiler_options(ets_physics)

add_library(ets_solvers solvers/CapacitanceMatrix.cpp solvers/ConnectedGroups.cpp solvers/ElectrostaticFields.cpp solvers/ElectrostaticSolver.cpp solvers/ElectrostaticVtuFields.cpp solvers/FixedNodePotentials.cpp solvers/LinearTetrahedron.cpp solvers/ReducedSystem.cpp solvers/SparseSolve.cpp solvers/SurfaceCharges.cpp)
add_library(ets::solvers ALIAS ets_solvers)
set_target_properties(ets_solvers PROPERTIES EXPORT_NAME solvers)

target_include_directories(ets_solvers PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                                              $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
# Eigen is used only inside the library (D-27): linked privately and only in the build tree, so
# the installed package doesn't depend on it.
target_link_libraries(ets_solvers PUBLIC ets::physics PRIVATE $<BUILD_INTERFACE:Eigen3::Eigen>)
target_compile_features(ets_solvers PUBLIC cxx_std_20)
ets_set_compiler_options(ets_solvers)
