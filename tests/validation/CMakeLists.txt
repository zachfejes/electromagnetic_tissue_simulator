# Validation benchmarks (D-143, D-144, D-158): solves on curved Gmsh meshes compared with
# exact answers. Coarse meshes are labelled `validation` and run on every PR; refinement
# studies are labelled `rigorous`. The meshes are made at build time from the .geo
# scripts in meshes/ (D-47, D-159).

include(EtsGmsh)

configure_file(ValidationMeshes.hpp.in generated/ValidationMeshes.hpp @ONLY)

add_executable(ets_validation_tests GmshMeshTest.cpp)
target_include_directories(ets_validation_tests PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ets_validation_tests PRIVATE ets::core ets::physics ets::solvers ets_test_support
                                                   GTest::gtest_main GTest::gmock)
ets_set_compiler_options(ets_validation_tests)
ets_add_gmsh_mesh(ets_validation_tests meshes/spherical-shell.geo)
gtest_discover_tests(ets_validation_tests PROPERTIES LABELS validation)
