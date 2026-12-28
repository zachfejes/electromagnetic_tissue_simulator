configure_file(TestFixtures.hpp.in generated/TestFixtures.hpp @ONLY)

# Test-only helpers shared by the unit and integration tests.
add_library(ets_test_support STATIC support/BenchmarkErrors.cpp support/ConvergenceCriteria.cpp
                                     support/ElectrostaticTestMeshes.cpp support/MeshReflection.cpp
                                     support/NestedRefinement.cpp support/SurfaceProjections.cpp
                                     support/VtuTestReader.cpp)
target_include_directories(ets_test_support PUBLIC support ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ets_test_support PUBLIC ets::core ets::physics GTest::gtest)
ets_set_compiler_options(ets_test_support)

add_executable(ets_unit_tests unit/core/BoxMeshGeneratorTest.cpp unit/core/MeshScenarioCheckTest.cpp unit/core/MeshValidationErrorTest.cpp unit/core/MshReaderTest.cpp unit/core/TetrahedralMeshTest.cpp
               unit/core/VersionTest.cpp unit/core/VtuWriterTest.cpp unit/physics/MaterialAssignmentTest.cpp unit/physics/MaterialPropertiesTest.cpp unit/physics/MaterialTest.cpp unit/physics/PropertyModelTest.cpp unit/physics/PropertyTableTest.cpp unit/physics/Tensor3Test.cpp unit/solvers/CapacitanceMatrixTest.cpp unit/solvers/ElectrostaticSolverTest.cpp
               unit/solvers/ElectrostaticVtuFieldsTest.cpp unit/support/BenchmarkErrorsTest.cpp unit/support/ConvergenceCriteriaTest.cpp unit/support/MeshReflectionTest.cpp
               unit/support/NestedRefinementTest.cpp unit/support/SurfaceProjectionsTest.cpp)
target_link_libraries(ets_unit_tests PRIVATE ets::core ets::physics ets::solvers ets_test_support GTest::gtest_main GTest::gmock)
ets_set_compiler_options(ets_unit_tests)
gtest_discover_tests(ets_unit_tests PROPERTIES LABELS unit)

add_executable(ets_integration_tests integration/MaterialsToVtuTest.cpp integration/MeshToVtuTest.cpp integration/SolveToVtuTest.cpp)
target_link_libraries(ets_integration_tests PRIVATE ets::core ets::physics ets::solvers ets_test_support GTest::gtest_main
                                                    GTest::gmock)
ets_set_compiler_options(ets_integration_tests)
gtest_discover_tests(ets_integration_tests PROPERTIES LABELS integration)

add_subdirectory(render)

if(ETS_BUILD_VALIDATION_TESTS)
  add_subdirectory(validation)
  # The examples' checks run each example on a mesh Gmsh makes from its .geo script, so they need
  # Gmsh, as the validation tests do (D-159, D-173).
  if(ETS_BUILD_EXAMPLES)
    add_subdirectory(examples)
  endif()
endif()
