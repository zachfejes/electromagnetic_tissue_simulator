# Library dependencies (D-6, D-28): use an installed copy if one is found,
# otherwise fetch the pinned version. Pins are full commit hashes, so a moved
# tag can't change what is built.

include(FetchContent)

# Eigen (D-142): header-only, used inside ets::solvers only; no Eigen type is in
# the public API (D-27). Renovate updates the version and commit together (see
# renovate.json). SYSTEM marks its headers as system headers, so the project's
# warnings-as-errors build doesn't apply to Eigen's own code.
set(ETS_EIGEN_VERSION 5.0.1)
set(ETS_EIGEN_COMMIT bc3b39870ecb690a623a3f49149a358b95c5781d)

FetchContent_Declare(
  Eigen3
  GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
  GIT_TAG ${ETS_EIGEN_COMMIT}
  GIT_SHALLOW FALSE
  SYSTEM
  FIND_PACKAGE_ARGS ${ETS_EIGEN_VERSION} NAMES Eigen3)

FetchContent_MakeAvailable(Eigen3)
