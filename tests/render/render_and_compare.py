"""End-to-end rendering test (D-116, D-118): render a .vtu file with ParaView and
compare the picture with a reviewed reference image.

Run with pvbatch, in the rendering image (D-117)::

    pvbatch render_and_compare.py <mesh.vtu> <reference.png> <output-dir>
    pvbatch render_and_compare.py <mesh.vtu> <reference.png> <output-dir> --update-reference

The mesh is drawn as surfaces with edges, coloured by the ``region`` cell array,
from a fixed camera direction, at a fixed size, on a white background. The
rendered picture is always written to ``<output-dir>/rendered.png``.

Comparison: the two pictures must have the same size, and a pixel counts as
different when any colour channel differs by more than CHANNEL_TOLERANCE (out of
255). The test fails when more than PIXEL_FRACTION_TOLERANCE of the pixels
differ, and then writes ``<output-dir>/difference.png``, with differing pixels in
red over a faded copy of the reference.

The reference changes only with ``--update-reference``, which overwrites it with
the new rendering; the change is then reviewed in its PR (D-118).

Prints ``RENDER TEST PASSED`` on success; CTest checks for that line.
"""

import argparse
import ctypes
import os
import shutil
import sys
from pathlib import Path

import numpy
from paraview.simple import (
    ColorBy,
    CreateView,
    GetColorTransferFunction,
    Render,
    ResetCamera,
    SaveScreenshot,
    Show,
    XMLUnstructuredGridReader,
)
from vtkmodules.util.numpy_support import numpy_to_vtk, vtk_to_numpy
from vtkmodules.vtkCommonDataModel import vtkImageData
from vtkmodules.vtkIOImage import vtkPNGReader, vtkPNGWriter

IMAGE_SIZE = (640, 480)
CHANNEL_TOLERANCE = 16
PIXEL_FRACTION_TOLERANCE = 0.005
# Region colours as RGB in 0–1, by region index: muscle (red), fat (yellow), skin
# (blue), so each layer is unmistakable.
REGION_COLOURS = ((0.80, 0.15, 0.15), (0.95, 0.80, 0.25), (0.25, 0.45, 0.85))


def render(mesh_path, image_path):
    """Renders the mesh to a PNG at IMAGE_SIZE."""
    reader = XMLUnstructuredGridReader(FileName=[str(mesh_path)])
    view = CreateView("RenderView")
    view.ViewSize = list(IMAGE_SIZE)
    view.OrientationAxesVisibility = 0
    display = Show(reader, view)
    display.Representation = "Surface With Edges"
    ColorBy(display, ("CELLS", "region"))
    # One fixed colour per region index, set explicitly rather than from a named
    # preset, so the picture doesn't depend on ParaView's preset list.
    lookup = GetColorTransferFunction("region")
    lookup.AutomaticRescaleRangeMode = "Never"
    lookup.RGBPoints = [value for index, colour in enumerate(REGION_COLOURS)
                        for value in (float(index), *colour)]
    # Look at the box from above one corner, with z up, then fit it in the view.
    view.CameraFocalPoint = [0.01, 0.01, 0.005]
    view.CameraPosition = [0.06, -0.03, 0.045]
    view.CameraViewUp = [0.0, 0.0, 1.0]
    ResetCamera(view)
    Render(view)
    SaveScreenshot(
        str(image_path),
        view,
        ImageResolution=list(IMAGE_SIZE),
        OverrideColorPalette="WhiteBackground",
    )


def read_png(path):
    """Returns a PNG as an array of shape (height, width, channels)."""
    reader = vtkPNGReader()
    reader.SetFileName(str(path))
    reader.Update()
    image = reader.GetOutput()
    width, height, _ = image.GetDimensions()
    pixels = vtk_to_numpy(image.GetPointData().GetScalars())
    return pixels.reshape(height, width, -1)[:, :, :3].astype(numpy.int16)


def write_png(pixels, path):
    """Writes an array of shape (height, width, 3) with values 0–255 as a PNG."""
    height, width, _ = pixels.shape
    image = vtkImageData()
    image.SetDimensions(width, height, 1)
    scalars = numpy_to_vtk(pixels.reshape(-1, 3).astype(numpy.uint8), deep=True)
    image.GetPointData().SetScalars(scalars)
    writer = vtkPNGWriter()
    writer.SetFileName(str(path))
    writer.SetInputData(image)
    writer.Write()


def compare(rendered_path, reference_path, difference_path):
    """Returns a list of problems; empty when the pictures match."""
    rendered = read_png(rendered_path)
    reference = read_png(reference_path)
    if rendered.shape != reference.shape:
        return [f"size {rendered.shape[1]}x{rendered.shape[0]} differs from the reference's "
                f"{reference.shape[1]}x{reference.shape[0]}"]
    different = (numpy.abs(rendered - reference) > CHANNEL_TOLERANCE).any(axis=2)
    fraction = different.mean()
    print(f"{different.sum()} of {different.size} pixels differ "
          f"({fraction:.4%}; tolerance {PIXEL_FRACTION_TOLERANCE:.2%})")
    if fraction <= PIXEL_FRACTION_TOLERANCE:
        return []
    overlay = (reference + 2 * 255) // 3
    overlay[different] = (255, 0, 0)
    write_png(overlay, difference_path)
    return [f"{fraction:.4%} of pixels differ, more than {PIXEL_FRACTION_TOLERANCE:.2%}; "
            f"see {difference_path}"]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("mesh", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("--update-reference", action="store_true",
                        help="overwrite the reference with the new rendering")
    arguments = parser.parse_args()

    arguments.output_dir.mkdir(parents=True, exist_ok=True)
    rendered_path = arguments.output_dir / "rendered.png"
    render(arguments.mesh, rendered_path)
    print(f"rendered {rendered_path}")

    if arguments.update_reference:
        shutil.copyfile(rendered_path, arguments.reference)
        print(f"updated the reference {arguments.reference}; review the change in its PR")
        return 0
    if not arguments.reference.exists():
        print(f"RENDER TEST FAILED: no reference image at {arguments.reference}; "
              f"review {rendered_path} and commit it with --update-reference")
        return 1
    problems = compare(rendered_path, arguments.reference,
                       arguments.output_dir / "difference.png")
    if problems:
        print("RENDER TEST FAILED: " + "; ".join(problems))
        return 1
    print("RENDER TEST PASSED")
    return 0


if __name__ == "__main__":
    status = main()
    # Leave with os._exit, never by returning or sys.exit (D-145). A normal exit runs the C++
    # global destructors, and ParaView's session singleton (vtkProcessModule) is one of them: it
    # destroys the render view, which releases its OpenGL resources through Mesa's OSMesa while
    # the process is shutting down. In 6 of 80 runs in CI, Mesa then waited forever on a lock
    # (futex_wait in st_framebuffers_purge), so the test printed RENDER TEST PASSED and hit its
    # 300 s timeout. os._exit skips those destructors. Everything the test needs is complete by
    # now: the PNGs are written and closed, and the result is printed; flush Python's streams and
    # the C library's (fflush(NULL)), which os._exit would otherwise discard.
    sys.stdout.flush()
    sys.stderr.flush()
    ctypes.CDLL(None).fflush(None)
    os._exit(status)
