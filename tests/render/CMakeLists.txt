# End-to-end rendering test (D-116, D-118): ets_render_box writes a box mesh to
# .vtu, then ParaView's pvbatch renders it and compares the picture with the
# reviewed reference in tests/fixtures/render/. Labelled `rigorous`; it runs in the
# rendering image (D-117), which has ParaView.
#
# The program is always built, so it is compiled and linted like other code. The
# tests are registered only when pvbatch is found; the rigorous workflow sets
# ETS_REQUIRE_RENDER_TEST so that a missing pvbatch fails the configure step
# instead of silently dropping the test.

add_executable(ets_render_box RenderBoxMain.cpp)
target_link_libraries(ets_render_box PRIVATE ets::core)
ets_set_compiler_options(ets_render_box)

find_program(ETS_PVBATCH pvbatch)
if(NOT ETS_PVBATCH)
  if(ETS_REQUIRE_RENDER_TEST)
    message(FATAL_ERROR "ETS_REQUIRE_RENDER_TEST is ON but pvbatch was not found")
  endif()
  message(STATUS "pvbatch not found: the rendering test is not registered")
  return()
endif()

set(render_output_dir ${CMAKE_CURRENT_BINARY_DIR}/output)
set(render_mesh ${render_output_dir}/box.vtu)
set(render_reference ${PROJECT_SOURCE_DIR}/tests/fixtures/render/box-regions.png)
set(render_script ${CMAKE_CURRENT_SOURCE_DIR}/render_and_compare.py)
set(render_command ${ETS_PVBATCH} --opengl-window-backend OSMesa ${render_script} ${render_mesh}
                   ${render_reference} ${render_output_dir})
file(MAKE_DIRECTORY ${render_output_dir})

add_test(NAME RenderBox.WriteMesh COMMAND ets_render_box ${render_mesh})
set_tests_properties(RenderBox.WriteMesh PROPERTIES LABELS rigorous TIMEOUT 60 FIXTURES_SETUP render_box_mesh)

add_test(NAME RenderBox.MatchesReference COMMAND ${render_command})
set_tests_properties(
  RenderBox.MatchesReference
  # A render takes seconds; the timeout stops a hang from using the job's hour.
  PROPERTIES LABELS rigorous TIMEOUT 300 FIXTURES_REQUIRED render_box_mesh PASS_REGULAR_EXPRESSION
             "RENDER TEST PASSED")

# The only way to change the reference image (D-118): build this target, then
# review the new image in the PR.
add_custom_target(
  update-render-reference
  COMMAND ets_render_box ${render_mesh}
  COMMAND ${render_command} --update-reference
  COMMENT "Overwriting ${render_reference} with a new rendering"
  VERBATIM)
