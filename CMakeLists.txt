cmake_minimum_required(VERSION 3.25)

project(
  ets
  VERSION 0.0.0
  DESCRIPTION "Electromagnetic simulation library"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ETS_BUILD_TESTS "Build the ets test suite" ${PROJECT_IS_TOP_LEVEL})
option(ETS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(ETS_ENABLE_COVERAGE "Instrument ets targets for Clang source-based coverage" OFF)
option(ETS_HARDENED_STDLIB "Check standard library preconditions in ets targets (_GLIBCXX_ASSERTIONS)" OFF)
option(ETS_ENABLE_SANITIZERS "Build ets targets with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(ETS_BUILD_VALIDATION_TESTS
       "Build the validation benchmarks, whose meshes Gmsh makes from .geo scripts (needs Gmsh)"
       ${ETS_BUILD_TESTS})
option(ETS_RIGOROUS_TESTS
       "Register the rigorous refinement studies, whose finest solves take minutes (needs the validation tests)"
       OFF)
option(ETS_BUILD_EXAMPLES "Build the example programs in examples/" ${PROJECT_IS_TOP_LEVEL})
option(ETS_REQUIRE_RENDER_TEST "Fail to configure if pvbatch, needed by the rendering test, is missing" OFF)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(GNUInstallDirs)
include(EtsCompilerOptions)
include(EtsDependencies)

add_subdirectory(src)

if(ETS_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(ETS_BUILD_TESTS)
  enable_testing()
  include(EtsTestDependencies)
  add_subdirectory(tests)
endif()

include(EtsInstall)
