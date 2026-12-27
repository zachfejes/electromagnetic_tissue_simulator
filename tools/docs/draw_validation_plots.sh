#!/bin/sh
# Redraws the validation page's convergence plots (docs/images/*-convergence.svg) from the
# snapshot tables in docs/validation-data (D-172). Run from the repository root.
set -eu
plot="python3 tools/docs/loglog_plot.py"
h_label="mean element size h (m)"
for study in concentric-spheres two-layer-spheres coaxial-cylinders; do
  $plot "docs/validation-data/$study.csv" "docs/images/$study-convergence.svg" --x h \
    --y potential,field,capacitance,nodal --slope=2 --slope=1 \
    --x-label "$h_label" --y-label "relative error"
done
$plot docs/validation-data/sphere-pair.csv docs/images/sphere-pair-convergence.svg \
  --x box_over_spacing --y grounded,natural,gap --slope=-3 \
  --x-label "box side over sphere spacing" --y-label "relative error, extrapolated to h = 0"
