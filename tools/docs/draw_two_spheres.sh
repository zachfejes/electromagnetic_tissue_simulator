#!/bin/sh
# Draws the two-sphere example's picture from its .vtu (D-173): the potential in the plane z = 0
# through both spheres' centres, with equipotentials every 0.1 V and arrows along E.
# Usage: tools/docs/draw_two_spheres.sh [IN.vtu [OUT.svg]]; run from the repository root, after
# building and running the example (ctest --preset clang -R TwoSpheresExample). The defaults
# redraw the documentation's picture.
set -eu
vtu=${1:-build/clang/tests/examples/output/two-spheres/two-spheres.vtu}
svg=${2:-docs/images/two-spheres-field.svg}
python3 "$(dirname "$0")/slice_plot.py" "$vtu" "$svg" \
  --window=-0.0045,0.0045,-0.0025,0.0025 --scale="0,1,potential φ (V)" \
  --levels=0.1,0.2,0.3,0.4,0.5,0.6,0.7,0.8,0.9 --arrow-spacing 0.0002 \
  --disc="-0.002,0,0.001,+1 V" --disc="0.002,0,0.0005,0 V" \
  --title "The potential, and the direction of E, in the plane z = 0 through both centres" \
  --key="contour,Equipotentials, every 0.1 V" --key="arrow,Direction of E in the plane (length not to scale)"
