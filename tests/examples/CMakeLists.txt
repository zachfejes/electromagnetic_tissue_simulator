# Runs the example programs on their meshes and checks their output (D-173), label `integration`.
# Each example's run is a fixture its checks require, so it runs once.

include(EtsGmsh)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

# The two-sphere example: meshed from its .geo at build time, run into output/two-spheres/, then
# its capacitance matrix and field checked against the exact open-space values.
ets_add_gmsh_mesh(${PROJECT_SOURCE_DIR}/examples/two-spheres/two-spheres.geo TARGETS ets_example_two_spheres)
set(two_spheres_output ${CMAKE_CURRENT_BINARY_DIR}/output/two-spheres)
# The run starts from an empty directory, so a file an earlier run left can't pass for this one's.
add_test(NAME TwoSpheresExample.Clean COMMAND ${CMAKE_COMMAND} -E rm -rf ${two_spheres_output})
set_tests_properties(TwoSpheresExample.Clean PROPERTIES FIXTURES_SETUP two_spheres_clean LABELS integration)
add_test(NAME TwoSpheresExample.Run
         COMMAND ets_example_two_spheres ${PROJECT_BINARY_DIR}/meshes/two-spheres.msh ${two_spheres_output})
# The run takes about three minutes in the Debug build and four times that under the sanitizers;
# the timeout, as the refinement studies', leaves room for a slow runner.
set_tests_properties(TwoSpheresExample.Run PROPERTIES FIXTURES_REQUIRED two_spheres_clean
                                                     FIXTURES_SETUP two_spheres_output LABELS integration
                                                     TIMEOUT 2700)
add_test(NAME TwoSpheresExample.Check COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_two_spheres.py)
set_tests_properties(
  TwoSpheresExample.Check
  PROPERTIES FIXTURES_REQUIRED two_spheres_output LABELS integration
             ENVIRONMENT "ETS_EXAMPLE_OUTPUT=${two_spheres_output};ETS_EXAMPLE_PROGRAM=$<TARGET_FILE:ets_example_two_spheres>")
# The documentation's picture is drawn from this run's .vtu by the same script, so a change to the
# file the library writes that the plot can't read fails here.
add_test(NAME TwoSpheresExample.Picture
         COMMAND sh ${PROJECT_SOURCE_DIR}/tools/docs/draw_two_spheres.sh ${two_spheres_output}/two-spheres.vtu
                 ${two_spheres_output}/two-spheres-field.svg)
set_tests_properties(TwoSpheresExample.Picture PROPERTIES FIXTURES_REQUIRED two_spheres_output LABELS integration)
