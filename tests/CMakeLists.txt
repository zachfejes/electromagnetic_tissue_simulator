add_executable(ets_unit_tests unit/core/BoxMeshGeneratorTest.cpp unit/core/MeshScenarioCheckTest.cpp unit/core/MeshValidationErrorTest.cpp unit/core/MshReaderTest.cpp unit/core/TetrahedralMeshTest.cpp
               unit/core/VersionTest.cpp)
configure_file(TestFixtures.hpp.in generated/TestFixtures.hpp @ONLY)
target_include_directories(ets_unit_tests PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ets_unit_tests PRIVATE ets::core GTest::gtest_main GTest::gmock)
ets_set_compiler_options(ets_unit_tests)
gtest_discover_tests(ets_unit_tests PROPERTIES LABELS unit)
