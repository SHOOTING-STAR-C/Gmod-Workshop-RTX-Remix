# 0626. Expose lens effects and bloom and add optional depth of field

28 December 2026 UTC · Accepted · RTX package

## Decision

Add Post-processing under RTX Remix, Remix settings. Reuse the existing panel
controls and validation. Leave runtime settings alone on open, require explicit
numeric choices and honour the common startup replay switch. A local reset
clears only this page's choices. The master switch and lens flare controls in
Common Remix settings still refer to the same choices. Bloom is independent.

The shipped runtime had no depth-of-field option. GMod's raster bokeh path
cannot process the path-traced scene. [Patch 0210](../../runtime/patches/0210-Add-an-optional-depth-of-field-pass-to-the-HDR-scene.patch)
adds one optional compute pass before bloom, using the existing HDR colour and
scratch targets. A signed blur radius is zero at the focus plane, with
depth-aware aperture samples outside it. Account for different guide and
display sizes. Keep the first-person model sharp and exclude its colour
from neighbouring samples. The HUD is composited later.

Depth of field starts off. When enabled, focus at the median of five centre
samples or at a distance chosen in game units. Blur scales from the radius
at 1080p. Skip poster tiles and VR. There is no effect on the Source renderer.
The other choices expose existing motion blur, shutter time, colour fringing,
vignette, lens flare and bloom settings. No screen-space reflection or
ambient occlusion pass is added.

See the [runtime checks](../../tools/tests/test_runtime_depth_of_field.py.md)
and [menu lifecycle tests](../../tools/tests/remix_settings_harness.lua.md).
