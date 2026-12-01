# Warning and instrumentation settings for ets's own targets (D-7, D-8).
# Applied per target with ets_set_compiler_options(), never globally, so
# fetched dependencies are built with their own flags.

set(ETS_WARNING_FLAGS
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
    -Wsign-conversion
    -Wold-style-cast
    -Wnon-virtual-dtor
    -Woverloaded-virtual
    -Wnull-dereference
    -Wdouble-promotion
    -Wformat=2
    -Wimplicit-fallthrough
    -Wcast-align
    -Wunused)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  list(APPEND ETS_WARNING_FLAGS -Wduplicated-cond -Wduplicated-branches -Wlogical-op
       -Wuseless-cast)
endif()

if(ETS_ENABLE_COVERAGE AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "ETS_ENABLE_COVERAGE requires Clang (source-based coverage, D-7).")
endif()

function(ets_set_compiler_options target)
  target_compile_options(${target} PRIVATE ${ETS_WARNING_FLAGS})
  if(ETS_WARNINGS_AS_ERRORS)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
  if(ETS_ENABLE_COVERAGE)
    target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    target_link_options(${target} PRIVATE -fprofile-instr-generate)
  endif()
endfunction()
