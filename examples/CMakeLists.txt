# Example programs: each shows, end to end, what the library can do (D-173). They are built with
# the library, linted like it, and run and checked by tests/examples/ whenever Gmsh is available.

# The two-sphere example: the capacitance matrix of two spheres in a grounded box, and the field
# with one sphere at +1 V.
add_executable(ets_example_two_spheres two-spheres/main.cpp)
target_link_libraries(ets_example_two_spheres PRIVATE ets::core ets::physics ets::solvers)
ets_set_compiler_options(ets_example_two_spheres)
