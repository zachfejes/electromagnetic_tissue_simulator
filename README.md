# electromagnetic-tissue-simulator

[![CI](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/workflows/ci.yml?query=branch%3Amain)
[![Rigorous tests](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/workflows/rigorous.yml/badge.svg?branch=main)](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/workflows/rigorous.yml?query=branch%3Amain)
[![Coverage](https://img.shields.io/endpoint?url=https%3A%2F%2Fzachfejes.github.io%2Felectromagnetic_tissue_simulator%2Fbadges%2Fcoverage.json)](https://github.com/zachfejes/electromagnetic_tissue_simulator/actions/workflows/ci.yml?query=branch%3Amain)
[![API docs](https://img.shields.io/badge/docs-API-blue)](https://zachfejes.github.io/electromagnetic_tissue_simulator/)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)

Tools and applications for simulating electromagnetic fields in relation to biological tissue.

`ets` is a C++20 library for low-frequency electromagnetic field simulation with the finite element method. See [`PROJECT.md`](PROJECT.md) for the scope, requirements, design decisions and milestones, and [`CLAUDE.md`](CLAUDE.md) for build and test commands.

## Building

Requires CMake 3.25+, Ninja, and GCC 13+ or Clang 17+. The dev container in `.devcontainer/` has everything.

```sh
cmake --preset clang
cmake --build --preset clang
ctest --preset clang
```

## Using the library

Install it, then use it from another CMake project:

```cmake
find_package(ets REQUIRED)
target_link_libraries(my_app PRIVATE ets::solvers) # or ets::core, ets::physics
```
