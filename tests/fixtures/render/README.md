# Rendering test reference images

Reviewed reference images for the end-to-end rendering test (`tests/render/`, D-116,
D-118). Each one is what ParaView should draw for a mesh the library writes.

| Image | Test | What it shows |
|---|---|---|
| `box-regions.png` | `RenderBox.MatchesReference` | A 20 mm × 20 mm × 10 mm box of three layers (muscle, fat, skin), drawn as surfaces with edges and coloured by region (muscle red, fat yellow, skin blue), from above one corner. |

## How the comparison works

The test renders at 640 × 480 and compares pixel by pixel. A pixel differs when any
colour channel differs by more than 16 (out of 255); the test fails when more than
0.5% of pixels differ. On failure, the CI run's `rendered-images` artifact holds
`rendered.png` and `difference.png` (differing pixels in red over a faded copy of
the reference). A failed run also prints `rendered.png` in the job log as base64,
between `BEGIN RENDERED PNG (base64)` and `END RENDERED PNG`, for anyone who can't
download artifacts.

## Changing a reference image

A reference image changes only deliberately (D-118):

1. In the rendering image (`ghcr.io/zachfejes/ets-ci-render`, D-117), build the
   `update-render-reference` target, which overwrites the reference with a new
   rendering:

   ```sh
   cmake --preset clang && cmake --build --preset clang --target update-render-reference
   ```

   Alternatively, take `rendered.png` from a CI run's `rendered-images` artifact.
2. Commit the new image, and say in the PR why it changed.
3. The reviewer compares the old and new images side by side (GitHub's image diff
   on the PR's Files tab) before approving.

Never update a reference image to make a failing test pass without explaining what
changed in the rendering and why that change is correct.
