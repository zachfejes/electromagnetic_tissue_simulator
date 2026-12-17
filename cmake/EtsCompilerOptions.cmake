# Warning, instrumentation and runtime-check settings for ets's own targets (D-7, D-8, D-133).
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

# AddressSanitizer finds out-of-bounds and use-after-free accesses, UndefinedBehaviorSanitizer
# finds undefined behaviour such as signed overflow and invalid casts; any finding aborts the
# test (D-133). Floating-point division by zero is not in the `undefined` group: inf and NaN are
# legitimate values here.
set(ETS_SANITIZER_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all
                        -fno-omit-frame-pointer)

if(ETS_ENABLE_SANITIZERS AND ETS_ENABLE_COVERAGE)
  message(FATAL_ERROR "ETS_ENABLE_SANITIZERS and ETS_ENABLE_COVERAGE are separate builds (D-133).")
endif()

function(ets_set_compiler_options target)
  target_compile_options(${target} PRIVATE ${ETS_WARNING_FLAGS})
  if(ETS_WARNINGS_AS_ERRORS)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
  if(ETS_HARDENED_STDLIB)
    # libstdc++'s precondition checks (front() on an empty vector, an out-of-range operator[],
    # and so on) abort with a message naming the call instead of leaving undefined behaviour.
    # They don't change the ABI (D-133).
    target_compile_definitions(${target} PRIVATE _GLIBCXX_ASSERTIONS)
  endif()
  if(ETS_ENABLE_SANITIZERS)
    target_compile_options(${target} PRIVATE ${ETS_SANITIZER_FLAGS})
    target_link_options(${target} PRIVATE ${ETS_SANITIZER_FLAGS})
  endif()
  if(ETS_ENABLE_COVERAGE)
    target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    target_link_options(${target} PRIVATE -fprofile-instr-generate)
  endif()
endfunction()
