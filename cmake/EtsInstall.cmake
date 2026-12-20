# Installs the ets libraries as a CMake package, so other projects can use
# find_package(ets) and link ets::core, ets::physics and ets::solvers (NFR-2, D-10).

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS ets_core ets_physics ets_solvers EXPORT etsTargets)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(
  EXPORT etsTargets
  NAMESPACE ets::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ets)

configure_package_config_file(cmake/etsConfig.cmake.in ${PROJECT_BINARY_DIR}/etsConfig.cmake
                              INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ets)
write_basic_package_version_file(${PROJECT_BINARY_DIR}/etsConfigVersion.cmake
                                 COMPATIBILITY SameMajorVersion)

install(FILES ${PROJECT_BINARY_DIR}/etsConfig.cmake ${PROJECT_BINARY_DIR}/etsConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ets)
