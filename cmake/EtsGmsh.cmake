# Gmsh for the validation benchmarks (D-47, D-158, D-159). Gmsh is a separate program,
# never linked (D-21): at build time it turns the checked-in .geo scripts into .msh
# files in the build tree. The version is pinned, because a different Gmsh can make a
# different mesh, and the benchmarks' tolerances are measured on this one.

set(ETS_GMSH_VERSION 4.15.2)

find_program(ETS_GMSH_EXECUTABLE gmsh)
if(NOT ETS_GMSH_EXECUTABLE)
  message(
    FATAL_ERROR
      "Gmsh ${ETS_GMSH_VERSION} is needed to build the validation tests, whose meshes are made "
      "from .geo scripts at build time (D-158). Install it (for example "
      "`pip install gmsh==${ETS_GMSH_VERSION}`, or use the dev container), or configure with "
      "-DETS_BUILD_VALIDATION_TESTS=OFF to build without the validation tests.")
endif()

execute_process(
  COMMAND ${ETS_GMSH_EXECUTABLE} -version
  OUTPUT_VARIABLE found_gmsh_version
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_VARIABLE gmsh_version_error
  ERROR_STRIP_TRAILING_WHITESPACE
  RESULT_VARIABLE gmsh_version_result)
# RESULT_VARIABLE is the exit code, or a message such as "No such file or directory" when the
# program could not be started at all.
if(NOT gmsh_version_result EQUAL 0)
  message(
    FATAL_ERROR
      "Could not run ${ETS_GMSH_EXECUTABLE} -version to check the Gmsh version (result: "
      "${gmsh_version_result}; error output: \"${gmsh_version_error}\"). Set "
      "ETS_GMSH_EXECUTABLE to a working Gmsh ${ETS_GMSH_VERSION}, or configure with "
      "-DETS_BUILD_VALIDATION_TESTS=OFF.")
endif()
if(NOT found_gmsh_version STREQUAL ETS_GMSH_VERSION)
  message(
    FATAL_ERROR
      "${ETS_GMSH_EXECUTABLE} is Gmsh \"${found_gmsh_version}\", but the validation tests need "
      "Gmsh ${ETS_GMSH_VERSION}: their tolerances are measured on its meshes (D-159). Install "
      "that version, or configure with -DETS_BUILD_VALIDATION_TESTS=OFF.")
endif()
message(STATUS "Gmsh ${found_gmsh_version}: ${ETS_GMSH_EXECUTABLE}")

# ets_add_gmsh_mesh(<geo-file> [OUTPUT <name>] [SET <parameter> <value>...] TARGETS <target>...)
#
# Meshes <geo-file> in 3D at build time into <build>/meshes/<name>.msh, and makes each <target>
# depend on it. <name> defaults to the .geo's name; SET passes parameters to the script
# (`gmsh -setnumber <parameter> <value>`), so one script can make several meshes, such as the same
# geometry at several sizes, each with its own OUTPUT name.
function(ets_add_gmsh_mesh geo_file)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "OUTPUT" "SET;TARGETS")
  get_filename_component(geo_name ${geo_file} NAME_WE)
  get_filename_component(geo_path ${geo_file} ABSOLUTE)
  if(arg_OUTPUT)
    set(name ${arg_OUTPUT})
  else()
    set(name ${geo_name})
  endif()
  list(LENGTH arg_SET set_length)
  math(EXPR set_odd "${set_length} % 2")
  if(set_odd)
    message(FATAL_ERROR "ets_add_gmsh_mesh(${geo_file}): SET takes <parameter> <value> pairs, got: ${arg_SET}")
  endif()
  set(parameters)
  while(arg_SET)
    list(POP_FRONT arg_SET parameter value)
    list(APPEND parameters -setnumber ${parameter} ${value})
  endwhile()
  set(output ${PROJECT_BINARY_DIR}/meshes/${name}.msh)
  ets_gmsh_command(command ${geo_path} ${output} ${parameters})
  add_custom_command(
    OUTPUT ${output}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/meshes
    COMMAND ${command}
    DEPENDS ${geo_path}
    COMMENT "Meshing ${geo_name}.geo into ${name}.msh with Gmsh ${ETS_GMSH_VERSION}"
    VERBATIM)
  add_custom_target(ets_mesh_${name} DEPENDS ${output})
  foreach(target IN LISTS arg_TARGETS)
    add_dependencies(${target} ets_mesh_${name})
  endforeach()
endfunction()

# The Gmsh command line every mesh uses: 3D, one thread (so the mesh is the same on every run),
# .msh 4.1 ASCII, warnings and errors only, followed by any extra options (such as -setnumber).
function(ets_gmsh_command out_var geo_path output)
  set(${out_var}
      ${ETS_GMSH_EXECUTABLE} -3 -nt 1 -format msh41 -v 2 ${ARGN} ${geo_path} -o ${output}
      PARENT_SCOPE)
endfunction()
