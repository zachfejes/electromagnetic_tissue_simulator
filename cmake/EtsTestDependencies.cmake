# Test-only dependencies (D-6, D-28): use an installed copy if one is found,
# otherwise fetch the pinned version. Pins are full commit hashes, so a moved
# tag can't change what is built.

include(FetchContent)

# Renovate updates the version and commit together (see renovate.json).
set(ETS_GOOGLETEST_VERSION 1.18.0)
set(ETS_GOOGLETEST_COMMIT 063de7e9578f82b369302001269680b4b1553359)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG ${ETS_GOOGLETEST_COMMIT}
  FIND_PACKAGE_ARGS ${ETS_GOOGLETEST_VERSION} NAMES GTest)

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)
