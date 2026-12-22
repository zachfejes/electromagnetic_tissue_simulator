# Pinned build environment for CI and the dev container (D-39).
# Base image pinned by digest; Ubuntu packages pinned to an archive snapshot, so a
# rebuild installs exactly the same versions. Renovate proposes updates to both.
#
# Gmsh (D-21, D-47, D-158), the separate program that turns the validation tests' .geo
# scripts into meshes, comes from its official Python wheel on PyPI, pinned by version
# and SHA-256 (updated by hand, like ParaView in docker/render/). The wheel is unpacked
# in a separate stage so it never becomes a layer of the final image; that stage's
# unzip is unpinned, but only extracts the checked wheel.
FROM ubuntu:24.04@sha256:562111b88caa79c71391c0c4d3c2114a7d5c35915c20561fd893cb1e07929e6b AS gmsh
ARG GMSH_VERSION=4.15.2
ARG GMSH_SHA256=4076a948ce22625330d1413d4982e22b5c69fc2f0f7951f5df64c778cf54108c
ADD https://files.pythonhosted.org/packages/py2.py3/g/gmsh/gmsh-${GMSH_VERSION}-py2.py3-none-manylinux_2_24_x86_64.whl /tmp/gmsh.whl
RUN actual=$(sha256sum /tmp/gmsh.whl | cut -d' ' -f1) \
 && if [ "${actual}" != "${GMSH_SHA256}" ]; then \
      echo "Gmsh wheel SHA-256 is ${actual}, expected ${GMSH_SHA256}" >&2; exit 1; \
    fi \
 && apt-get update && apt-get install -y --no-install-recommends unzip \
 && mkdir -p /tmp/wheel /opt/gmsh/lib \
 && unzip -q /tmp/gmsh.whl -d /tmp/wheel \
 && cp /tmp/wheel/gmsh.py /opt/gmsh/ \
 && cp /tmp/wheel/gmsh-${GMSH_VERSION}.data/data/lib/libgmsh.so.* /opt/gmsh/lib/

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
      python3 \
      libgl1 \
      libglu1-mesa \
      libx11-6 \
      libxcursor1 \
      libxext6 \
      libxfixes3 \
      libxft2 \
      libxinerama1 \
      libxrender1 \
      libfontconfig1 \
      libgomp1 \
 && rm -rf /var/lib/apt/lists/*

# Gmsh: the module and library from the wheel, and a `gmsh` command. The wheel's own
# command script starts with `#!/usr/bin/env python`, which this image doesn't have, so
# the image ships the same three lines run by python3. libgmsh loads the X11 and GL
# client libraries above even when meshing without a display; no X server is needed.
COPY --from=gmsh /opt/gmsh /opt/gmsh
COPY gmsh /usr/local/bin/gmsh

# Print tool versions at build time, so the image's contents appear in the build log.
RUN g++ --version | head -1 \
 && clang++ --version | head -1 \
 && clang-tidy --version | grep -i version \
 && clang-format --version \
 && llvm-cov --version | grep -i version \
 && cmake --version | head -1 \
 && doxygen --version \
 && command -v run-clang-tidy \
 && gmsh -version

LABEL org.opencontainers.image.source="https://github.com/zachfejes/electromagnetic_tissue_simulator"
LABEL org.opencontainers.image.description="Pinned build environment for ets CI and development"
LABEL org.opencontainers.image.licenses="Apache-2.0"
