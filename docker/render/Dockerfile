# Rendering image for the rigorous tests (D-117): the main CI image plus a headless
# ParaView, used by the end-to-end rendering test (D-116). Only the `rigorous` job
# uses it, so the jobs that run on every push don't pull ParaView.
#
# ParaView comes from Kitware's official Linux binary release, pinned by version
# and SHA-256. Ubuntu's own package is the desktop application, not this build.

ARG BASE_IMAGE=ghcr.io/zachfejes/ets-ci@sha256:5d09244073254e834d3324ac000a4ccd35f1eba2f1f5bb372e698ce547de96e0

# Download and unpack in a separate stage, so the archive itself never becomes a
# layer of the final image.
FROM ${BASE_IMAGE} AS paraview
ARG PARAVIEW_SERIES=6.2
ARG PARAVIEW_VERSION=6.2.0
ARG PARAVIEW_SHA256=242052db6569073cb77c9e683c8a81a4cd31c06b0901818f72c9c23546420e46
ADD https://www.paraview.org/files/v${PARAVIEW_SERIES}/ParaView-${PARAVIEW_VERSION}-MPI-Linux-Python3.12-x86_64.tar.gz /tmp/paraview.tar.gz
RUN actual=$(sha256sum /tmp/paraview.tar.gz | cut -d' ' -f1) \
 && if [ "${actual}" != "${PARAVIEW_SHA256}" ]; then \
      echo "ParaView archive SHA-256 is ${actual}, expected ${PARAVIEW_SHA256}" >&2; exit 1; \
    fi \
 && mkdir /opt/paraview \
 && tar -xzf /tmp/paraview.tar.gz -C /opt/paraview --strip-components=1 \
 && rm /tmp/paraview.tar.gz
# Remove the desktop application and its Qt libraries, which headless rendering never
# loads, to shrink the image. The library check and smoke render below fail if
# anything pvbatch or pvpython needs was removed. Sizes are printed for the log.
RUN echo "ParaView bundle before trimming: $(du -sh /opt/paraview | cut -f1)" \
 && du -h -d 2 /opt/paraview/lib | sort -h | tail -15 \
 && find /opt/paraview/lib -type f -size +20M -exec du -h {} + | sort -h | tail -30 \
 && rm -f /opt/paraview/bin/paraview /opt/paraview/bin/paraview-real \
          /opt/paraview/lib/libQt6* /opt/paraview/lib/libpq* \
 && echo "ParaView bundle after trimming: $(du -sh /opt/paraview | cut -f1)"

FROM ${BASE_IMAGE}
# System libraries the ParaView binaries load that the CI image lacks, from the same
# Ubuntu archive snapshot as the CI image (D-39). VTK loads the X11 client
# libraries at run time even when rendering off screen; no X server is needed.
ARG UBUNTU_SNAPSHOT=20261115T000000Z
RUN apt-get update --snapshot "${UBUNTU_SNAPSHOT}" \
 && apt-get install -y --no-install-recommends --snapshot "${UBUNTU_SNAPSHOT}" \
      libpciaccess0 \
      libx11-6 \
      libxcursor1 \
 && rm -rf /var/lib/apt/lists/*
COPY --from=paraview /opt/paraview /opt/paraview
# Fail with the full list if pvbatch or pvpython, or anything they load, still can't
# find a shared library, instead of one missing library per build. The bundle's
# desktop-only parts (the Qt GUI, X11, GPU drivers) are not checked: headless
# rendering doesn't load them.
RUN missing=$(for f in /opt/paraview/bin/pvbatch-real /opt/paraview/bin/pvpython-real; do \
               ldd "$f" 2>/dev/null | grep 'not found'; done | sort -u) \
 && if [ -n "${missing}" ]; then echo "Missing shared libraries:" >&2; echo "${missing}" >&2; exit 1; fi
ENV PATH=/opt/paraview/bin:${PATH}
# No display or GPU in CI: render in software, off screen, through OSMesa.
ENV VTK_DEFAULT_OPENGL_WINDOW=vtkOSOpenGLRenderWindow

# Smoke test: render a sphere off screen and check a non-empty PNG comes out, so an
# image that can't render fails here rather than in the rigorous job.
COPY smoke_render.py /tmp/smoke_render.py
# On failure, print the backend options and re-run with detailed logging, so one
# build gives enough to diagnose.
RUN pvbatch --version \
 && if ! pvbatch --opengl-window-backend OSMesa /tmp/smoke_render.py /tmp/smoke.png; then \
      pvbatch --help | grep -i -B1 -A4 'backend' || true; \
      pvbatch --opengl-window-backend OSMesa --verbosity=TRACE /tmp/smoke_render.py /tmp/smoke.png 2>&1 | grep -v vtkObjectFactory | tail -80; \
      exit 1; \
    fi \
 && test -s /tmp/smoke.png \
 && rm /tmp/smoke_render.py /tmp/smoke.png

LABEL org.opencontainers.image.source="https://github.com/zachfejes/electromagnetic_tissue_simulator"
LABEL org.opencontainers.image.description="ets CI image plus headless ParaView, for the rendering test"
LABEL org.opencontainers.image.licenses="Apache-2.0"
