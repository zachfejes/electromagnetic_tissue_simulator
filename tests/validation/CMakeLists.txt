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

# The refinement studies are always built, so they are compiled and linted like other code, but
# registered only with ETS_RIGOROUS_TESTS: the finest solves take minutes (D-160).
add_executable(ets_refinement_tests ConcentricSpheresRefinementTest.cpp)
target_link_libraries(ets_refinement_tests PRIVATE ets_validation_support GTest::gtest_main)
ets_set_compiler_options(ets_refinement_tests)
ets_add_gmsh_mesh(meshes/spherical-shell.geo TARGETS ets_validation_tests ets_refinement_tests)

if(ETS_RIGOROUS_TESTS)
  foreach(mesh_size 0.25 0.125 0.0625)
    ets_add_gmsh_mesh_test(ConcentricSpheres.Mesh.h${mesh_size} meshes/spherical-shell.geo
                           spherical-shell-h${mesh_size} ${mesh_size} concentric_spheres_meshes)
  endforeach()
  # One CTest test for the whole study, not one per gtest test: each gtest test in its own process
  # would repeat the suite's solves, minutes each.
  add_test(NAME ConcentricSpheres.Refinement COMMAND ets_refinement_tests)
  set_tests_properties(ConcentricSpheres.Refinement PROPERTIES LABELS rigorous TIMEOUT 1800
                                                              FIXTURES_REQUIRED concentric_spheres_meshes)
endif()
