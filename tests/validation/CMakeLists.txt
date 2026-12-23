# Validation benchmarks (D-143, D-144, D-158, D-160): solves on curved Gmsh meshes compared with
# exact answers. Coarse meshes are labelled `validation` and run on every PR; refinement studies
# are labelled `rigorous`. The coarse meshes are made at build time from the .geo scripts in
# meshes/ (D-159); the refinement levels are made by fixture tests, so only a rigorous run pays
# for them.

include(EtsGmsh)

configure_file(ValidationMeshes.hpp.in generated/ValidationMeshes.hpp @ONLY)

# The benchmarks' exact solutions and solves, shared by the per-PR tests and the refinement
# studies.
add_library(ets_validation_support STATIC ConcentricSpheres.cpp)
target_include_directories(ets_validation_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
                                                         ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ets_validation_support PUBLIC ets::core ets::physics ets::solvers ets_test_support)
ets_set_compiler_options(ets_validation_support)

add_executable(ets_validation_tests GmshMeshTest.cpp ConcentricSpheresTest.cpp)
target_link_libraries(ets_validation_tests PRIVATE ets_validation_support GTest::gtest_main GTest::gmock)
ets_set_compiler_options(ets_validation_tests)
gtest_discover_tests(ets_validation_tests PROPERTIES LABELS validation)

ets_add_gmsh_mesh(meshes/spherical-shell.geo TARGETS ets_validation_tests)
