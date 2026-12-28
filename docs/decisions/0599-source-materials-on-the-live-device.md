# 0599. Switch Source materials on the live D3D9 device

27 December 2026 UTC. Package candidate requested after the in-game switch shipped.
Supersedes the fixed-only material decision in [0597](0597-in-game-renderer-switch.md).
The control, process preference, presentation queue, VR and poster rules stay in place.

## Device and shader selection

The RTX package requests Source level 95 and Shader Model 3 at device creation. Players
need no new Steam option. DXVK admits shader bytecode through version 3 and Source registers
its full shader set. The loader's original, signed fixed-only fix suppresses comparisons used
to upload vertex and pixel constants. When the player allows render recipes and the high
library is present, the menu's [engine guard](../../engine_guard/render_recipes.cpp)
restores the stock comparison in memory. A single complete matching instruction sequence
is required. The package keeps the original signed files, allowlist and three other classic
shader and material guards. No Steam file changes.

The [native controller](../../engine_guard/material_mode.cpp) asks the two existing
`ShaderDLL004` objects for their fixed-function shaders. It checks the game interfaces,
the queue guard and the frame entry before installing the callbacks. A fixed view selects
DX7 ahead of DX6 when both implement the same material. Draw helpers without fixed variants,
including depth writes and the game's own screen shaders, remain registered. The programmable
view goes through the engine's ordinary lookup. Both paths use vertex data readable by
the fixed-function side. The character renderer validates the resident libraries and resets
its vertex and alpha-pass decisions when the family changes. It keeps the same instances.

## Frame order

1. The [client controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua)
   requests the raster presentation path. It waits for the runtime to acknowledge the request,
   releases the water replacements and enables the map's own visibility and reflection cameras.
   A frame must advance before the material system changes the vertex layout.
2. The menu module services the material request on the owning thread before the next
   `BeginFrame`, outside a material frame. It drains queued work, suspends threading through
   the checked engine method, and asks `ReloadMaterials` to rebuild materials and geometry.
   It retires the engine's idle world lists before allowing another draw, then resumes
   threading only if it was enabled. No model or collision file is flushed.
3. The panel identifies the installed stock family with **DX9** and a confirmed program pair
   with **SM 3.0**. The game delays shadow activation until several more frames have completed. The original GMod mirror can now
   enter the host's visibility set. Native glass replaces the texture tags used for tracing.
4. On the way back, stop screen effects before requesting fixed materials. Restore water
   and the previous lighting values when the material system acknowledges the fixed family.
   Allow the queued console writes to run, request tracing and wait for a traced frame.
   A reversal during this sequence updates the preference. The controller services it
   only after that acknowledgement. Otherwise the water and material fixers that have
   just started can overlap another material reload on the preceding presentation.
   A map change releases the old scene while remembering the player's choice.

The [reversal probe](../../tools/qa/renderer_reversal_probe.lua.md) asks for Source
from the very hook that restores the RTX materials and water. It requires an observable
return to the fixed renderer on every cycle and keeps a screen effect active throughout.

An explicit DirectX level remains under player control. At level 90 the game can
still use HDR lightmaps. The fixed wall shader displayed those lightmaps much too dark.
When the registered DX9 family and programmable device are available, let Source
select its level-90 shaders for that view without changing the launch argument.
Below level 90, or with a fixed-only installation, keep the earlier compatibility path.

### Why the idle lists matter

On `gm_construct` the two families used 199 and 211 material sort IDs. The engine reused a
list allocated for the old count even after a full material reload. The
[world-list check](../../engine_guard/world_lists.cpp) starts from the renderer's list
factory, checks both sort queries and requires one engine cleanup routine with the same
pool and pop operation, four matching sort groups, destruction and a loop back to the pool.
The menu validates each code range separately. It never reads or resizes the list objects.
If a game update changes those relationships, the package selects fixed shaders at startup
and omits the live material switch. The older presentation control remains available.

## Presentation

[Runtime patch 0211](../../runtime/patches/0211-Reconstruct-the-Source-shader-camera-and-keep-DX9-sc.patch)
reconstructs the world camera from the shader registers. It rejects bad matrices and excludes
the weapon depth range from world tracking. Water and screen effects can copy the back buffer
while the scene is still drawing. Their off-screen targets keep their original dimensions.
A reconstructed scene uses the final main depth attachment. Shader-family changes invalidate
the old temporal history. Source's own water pass supplies its reflections. DXSO omits vertex
capture output for the opt-in GMod shader path, where those draws are rasterized.

[Patch 0212](../../runtime/patches/0212-Keep-the-GMod-HDR-scene-copy-ahead-of-traced-view-mo.patch)
keeps the HDR effects copy ahead of first-person draws. The game still gets its square image.
Only that intermediate copy, identified by its back buffer source, lack of rectangles, target
format and 512 by 512 extent, stops forcing an early RTX composite. Screen readbacks and the
full-frame copy keep their existing behaviour.

[Patch 0213](../../runtime/patches/0213-Reset-Source-FSR-interpolation-at-shader-switches-an.patch)
passes a Source history reset to the FidelityFX interpolation callback with its exact
64-bit frame ID and context. The SDK's own reset is preserved. All four Source upscaler
inputs and both generation inputs return to their declared Vulkan image layouts after
dispatch, including when the SDK returns an error.

The device supports SM3. The individual program versions are the ones the game selects for
each material. For example, the Source SDK has [model shader 3 variants](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/materialsystem/stdshaders/vertexlitgeneric_dx9_helper.cpp#L800-L811)
and a [water vertex shader 2 variant](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/materialsystem/stdshaders/water.cpp#L216-L219).
[Patch 0214](../../runtime/patches/0214-Report-observed-SM3-world-draws-with-the-submitted-S.patch)
keeps the observation of a paired vertex and pixel shader 3.0 draw with the scene
sent to the command stream. The second result of `SourceShadersV1` requires the
active Source family and the observation from this visit. The menu can therefore
report SM3 independently of the configured level. The first result lets screen
effects run on a DX9 scene even if no 3.0 pair has been observed.

## Limits and verification

A refresh can pause play for several seconds. Shader compilation on a cold start can add
more time. Reprojection still lacks per-bone velocities. The raster path retains the existing
guard for unsupported third-party shader programs. Timing, visuals and frame-generation
evidence belong in the [test report](../handover/source-sm3-report.md).
