#!/usr/bin/env bash
# Builds with Clang source-based coverage, runs every test, and applies the
# coverage gate (D-7). Usage, from the repository root:
#   tools/coverage/run_coverage.sh [--badge-json <file>]
set -euo pipefail

build_dir=build/coverage
llvm_profdata=${LLVM_PROFDATA:-llvm-profdata}
llvm_cov=${LLVM_COV:-llvm-cov}

cmake --preset coverage
cmake --build --preset coverage
rm -rf "${build_dir}/profiles"
ctest --preset coverage
"${llvm_profdata}" merge -sparse "${build_dir}"/profiles/*.profraw -o "${build_dir}/coverage.profdata"

mapfile -t binaries < <(find "${build_dir}/tests" -maxdepth 1 -type f -executable -name 'ets_*_tests' | sort)
python3 tools/coverage/coverage_gate.py \
  --profdata "${build_dir}/coverage.profdata" \
  --llvm-cov "${llvm_cov}" \
  --source-root . \
  "$@" \
  "${binaries[@]}"
