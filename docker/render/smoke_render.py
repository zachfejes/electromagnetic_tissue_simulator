"""Smoke test for the rendering image: render a sphere off screen to a PNG.

Run with pvbatch: ``pvbatch smoke_render.py <output.png>``.
"""

import sys

from paraview.simple import GetActiveViewOrCreate, Render, SaveScreenshot, Show, Sphere

if len(sys.argv) != 2:
    sys.exit("usage: pvbatch smoke_render.py <output.png>")

view = GetActiveViewOrCreate("RenderView")
view.ViewSize = [320, 240]
Show(Sphere(), view)
Render(view)
SaveScreenshot(sys.argv[1], view, ImageResolution=[320, 240])
print(f"rendered {sys.argv[1]}")
