# Pinned build environment for CI and the dev container (D-39).
# Base image pinned by digest; Ubuntu packages pinned to an archive snapshot, so a
# rebuild installs exactly the same versions. Renovate proposes updates to both.
FROM ubuntu:24.04@sha256:562111b88caa79c71391c0c4d3c2114a7d5c35915c20561fd893cb1e07929e6b

ARG UBUNTU_SNAPSHOT=20261115T000000Z

ENV DEBIAN_FRONTEND=noninteractive

# The base image has no CA certificates, and the snapshot archive is served over
# HTTPS. Bootstrap them from the regular archive first (apt checks package signatures
# either way); the snapshot install below then replaces them with the snapshot version.
RUN apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates \
 && rm -rf /var/lib/apt/lists/*

# GCC 13 and Clang/LLVM 18 are the Ubuntu 24.04 defaults (D-39: GCC 13+, Clang 17+).
# PlantUML (with a headless Java runtime) and Graphviz render the class diagrams in
# the Doxygen docs (D-115).
RUN apt-get update --snapshot "${UBUNTU_SNAPSHOT}" \
 && apt-get install -y --no-install-recommends --allow-downgrades --snapshot "${UBUNTU_SNAPSHOT}" \
      ca-certificates \
      git \
      g++ \
      clang \
      clang-tidy \
      clang-format \
      llvm \
      libclang-rt-dev \
      cmake \
      ninja-build \
      doxygen \
      graphviz \
      plantuml \
      python3 \
 && rm -rf /var/lib/apt/lists/*

# Print tool versions at build time, so the image's contents appear in the build log.
RUN g++ --version | head -1 \
 && clang++ --version | head -1 \
 && clang-tidy --version | grep -i version \
 && clang-format --version \
 && llvm-cov --version | grep -i version \
 && cmake --version | head -1 \
 && doxygen --version \
 && dot -V \
 && java -version \
 && test -f /usr/share/plantuml/plantuml.jar \
 && command -v run-clang-tidy

LABEL org.opencontainers.image.source="https://github.com/zachfejes/electromagnetic_tissue_simulator"
LABEL org.opencontainers.image.description="Pinned build environment for ets CI and development"
LABEL org.opencontainers.image.licenses="Apache-2.0"
