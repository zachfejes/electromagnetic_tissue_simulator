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

# ParaView field-reading test (D-155): ets_write_fields solves a problem with an exact answer and
# writes it with vtuFields as ASCII and binary .vtu; pvbatch reads each file with ParaView's reader
# and checks every value. Labelled `rigorous`, like the rendering test.
add_executable(ets_write_fields WriteFieldsMain.cpp)
target_link_libraries(ets_write_fields PRIVATE ets::core ets::physics ets::solvers)
ets_set_compiler_options(ets_write_fields)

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

set(fields_ascii ${render_output_dir}/fields-ascii.vtu)
set(fields_binary ${render_output_dir}/fields-binary.vtu)
set(fields_script ${CMAKE_CURRENT_SOURCE_DIR}/read_and_check_fields.py)

add_test(NAME ParaViewFields.Write COMMAND ets_write_fields ${fields_ascii} ${fields_binary})
set_tests_properties(ParaViewFields.Write PROPERTIES LABELS rigorous TIMEOUT 60 FIXTURES_SETUP
                                                     paraview_fields)

foreach(encoding ascii binary)
  string(SUBSTRING ${encoding} 0 1 first)
  string(TOUPPER ${first} first)
  string(SUBSTRING ${encoding} 1 -1 rest)
  add_test(NAME ParaViewFields.Read${first}${rest} COMMAND ${ETS_PVBATCH} ${fields_script}
                                                        ${fields_${encoding}})
  set_tests_properties(
    ParaViewFields.Read${first}${rest}
    # Reading takes seconds; the timeout stops a hang from using the job's hour.
    PROPERTIES LABELS rigorous TIMEOUT 120 FIXTURES_REQUIRED paraview_fields PASS_REGULAR_EXPRESSION
               "FIELD READ CHECK PASSED")
endforeach()

# The only way to change the reference image (D-118): build this target, then
# review the new image in the PR.
add_custom_target(
  update-render-reference
  COMMAND ets_render_box ${render_mesh}
  COMMAND ${render_command} --update-reference
  COMMENT "Overwriting ${render_reference} with a new rendering"
  VERBATIM)
