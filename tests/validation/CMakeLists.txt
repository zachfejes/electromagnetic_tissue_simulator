# Validation benchmarks (D-143, D-144, D-158, D-160): solves on curved Gmsh meshes compared with
# exact answers. Coarse meshes are labelled `validation` and run on every PR; refinement studies
# are labelled `rigorous`. The coarse meshes are made at build time from the .geo scripts in
# meshes/ (D-159); the refinement studies refine them in memory by careful nesting (D-163).

include(EtsGmsh)

configure_file(ValidationMeshes.hpp.in generated/ValidationMeshes.hpp @ONLY)

# The benchmarks' exact solutions and solves, shared by the per-PR tests and the refinement
# studies.
add_library(ets_validation_support STATIC CoaxialCylinders.cpp ConcentricSpheres.cpp RefinementStudy.cpp
                                            SpherePair.cpp TwoLayerSpheres.cpp)
target_include_directories(ets_validation_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
                                                         ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ets_validation_support PUBLIC ets::core ets::physics ets::solvers ets_test_support)
ets_set_compiler_options(ets_validation_support)

add_executable(ets_validation_tests GmshMeshTest.cpp CoaxialCylindersTest.cpp ConcentricSpheresTest.cpp
                                    SpherePairTest.cpp TwoLayerSpheresTest.cpp)
target_link_libraries(ets_validation_tests PRIVATE ets_validation_support GTest::gtest_main GTest::gmock)
ets_set_compiler_options(ets_validation_tests)
gtest_discover_tests(ets_validation_tests PROPERTIES LABELS validation)

# The refinement studies are always built, so they are compiled and linted like other code, but
# registered only with ETS_RIGOROUS_TESTS: the finest solves take minutes (D-160).
add_executable(ets_refinement_tests CoaxialCylindersRefinementTest.cpp ConcentricSpheresRefinementTest.cpp
                                    SpherePairRefinementTest.cpp TwoLayerSpheresRefinementTest.cpp)
target_link_libraries(ets_refinement_tests PRIVATE ets_validation_support GTest::gtest_main)
ets_set_compiler_options(ets_refinement_tests)
ets_add_gmsh_mesh(meshes/spherical-shell.geo TARGETS ets_validation_tests ets_refinement_tests)
ets_add_gmsh_mesh(meshes/two-layer-octant.geo TARGETS ets_validation_tests ets_refinement_tests)
ets_add_gmsh_mesh(meshes/coaxial-section.geo TARGETS ets_validation_tests ets_refinement_tests)
ets_add_gmsh_mesh(meshes/sphere-pair-octant.geo TARGETS ets_validation_tests ets_refinement_tests)
# The sphere pair study's other box sizes, three, six and eight times the spheres' spacing (D-169).
foreach(box_side 12 24 32)
  ets_add_gmsh_mesh(meshes/sphere-pair-octant.geo OUTPUT sphere-pair-octant-L${box_side} SET boxSide ${box_side}
                    TARGETS ets_refinement_tests)
endforeach()

if(ETS_RIGOROUS_TESTS)
  # One CTest test per study, not one per gtest test: each gtest test in its own process would
  # repeat the suite's solves, minutes each. The filter runs one study's suite, so its solves run
  # once and the other studies' not at all. CI runs the studies side by side (D-168); the timeout
  # leaves room for a slow runner: the two-layer study has taken 1030 s to 1730 s in CI.
  foreach(study ConcentricSpheres TwoLayerSpheres CoaxialCylinders SpherePair)
    add_test(NAME ${study}.Refinement COMMAND ets_refinement_tests --gtest_filter=${study}Refinement.*)
    set_tests_properties(${study}.Refinement PROPERTIES LABELS rigorous TIMEOUT 2700)
  endforeach()
endif()
