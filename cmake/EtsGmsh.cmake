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
  RESULT_VARIABLE gmsh_version_result)
if(NOT gmsh_version_result EQUAL 0 OR NOT found_gmsh_version STREQUAL ETS_GMSH_VERSION)
  message(
    FATAL_ERROR
      "${ETS_GMSH_EXECUTABLE} is Gmsh \"${found_gmsh_version}\", but the validation tests need "
      "Gmsh ${ETS_GMSH_VERSION}: their tolerances are measured on its meshes (D-159). Install "
      "that version, or configure with -DETS_BUILD_VALIDATION_TESTS=OFF.")
endif()
message(STATUS "Gmsh ${found_gmsh_version}: ${ETS_GMSH_EXECUTABLE}")

# ets_add_gmsh_mesh(<target> <geo-file>)
#
# Meshes <geo-file> in 3D into <build>/meshes/<name>.msh (the .geo's name with .msh),
# in .msh 4.1 ASCII, on one thread so the mesh is the same on every run, and makes
# <target> depend on it.
function(ets_add_gmsh_mesh target geo_file)
  get_filename_component(name ${geo_file} NAME_WE)
  get_filename_component(geo_path ${geo_file} ABSOLUTE)
  set(output ${PROJECT_BINARY_DIR}/meshes/${name}.msh)
  add_custom_command(
    OUTPUT ${output}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/meshes
    COMMAND ${ETS_GMSH_EXECUTABLE} -3 -nt 1 -format msh41 -v 2 ${geo_path} -o ${output}
    DEPENDS ${geo_path}
    COMMENT "Meshing ${name}.geo with Gmsh ${ETS_GMSH_VERSION}"
    VERBATIM)
  add_custom_target(${target}_${name} DEPENDS ${output})
  add_dependencies(${target} ${target}_${name})
endfunction()
