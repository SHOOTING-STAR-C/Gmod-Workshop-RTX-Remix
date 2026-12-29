# 0597. Switch between path tracing and Source lighting in the current map

Local candidate, 27 December 2026 UTC. Package only. Addresses
[issue 28](https://github.com/SheepyLord/Gmod-Workshop-RTX-Remix/issues/28).

Published the same day. Superseded in part: the fixed-function materials of Source by
[0599](0599-source-materials-on-the-live-device.md), what becomes of the water at a switch by
[0630](0630-keep-live-map-effects.md) and [0644](0644-one-splash-per-hit-in-source.md), the
controller's poll and its pause by [0643](0643-the-order-and-the-limits-of-a-switch.md).

## What a player can do

Open **Q > RTX Remix > Start here** and change **RTX path tracing**. The same switch appears under
**Common Remix settings**. It applies to the current view and follows the player to the next map in
the same process. A new game process starts with the normal Remix settings.
`nativeloader_rtx_toggle` can be bound to a key. `nativeloader_rtx 0` and `nativeloader_rtx 1`
choose a specific renderer. The older `rtx_toggle_raytracing` command uses the same switch.

A short pause is acceptable. Dropping the player, replacing the running process, recreating the device
and requiring a Steam launch option would all defeat the purpose. Retain the D3D9 device, DXVK,
the presentation queue and the game's live entities and input state. Keep the package's safety
guards and startup shader support. Source lighting therefore uses the game's fixed-function
materials. A stock shader-model 3 launch can look different, especially on water and glossy materials.

## Why the existing toggle was insufficient

NVIDIA's [Remix options](https://github.com/NVIDIAGameWorks/dxvk-remix/blob/main/RtxOptions.md?plain=1)
describe a raster fallback. On the released package, `RemixConfig.SetRaytracing(false)` returned the
game image but left the skyline missing on `gm_construct`. The engine still drew the whole map for
Remix, the water add-on hid the map's surfaces, and the runtime skipped its upscaler and interpolation
dispatches. Its options still named DLSS. A setting alone cannot tell the player what actually ran.

## Renderer and presentation

The [client module](../../engine_guard/README.md) uses a versioned export with an integer request and
an integer result. It accepts no path or caller-provided address. A missing export leaves older packages
alone. The front end takes the request between frame batches. A command on the same stream switches
the renderer and resets reconstruction history. The switch never edits Remix settings or the loader's
allowlist. A temporary spawn-icon toggle cannot reactivate the path tracer over the player's choice.

Only the main, single-sample back buffer participates. The game retains its public viewport. For DLSS
Super Resolution (including a request for ray reconstruction) or FSR, draw the world at the chosen
input size with a subpixel sample and a matching scissor. Use the main perspective camera, excluding
the early 3D sky and short weapon depth ranges. Resolve before screen UI, a back-buffer read or the
end of the frame. Restore the full viewport for the HUD. A stale input size is stretched once to fill
the display. A failed upscaler falls back to display size. An unsupported upscaler uses native resolution.

[DLSS frame generation](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_G.md)
and [FSR](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/super-resolution-upscaler/) need inputs
the path tracer normally creates. Copy the hardware depth on the GPU. Reproject into the previous
view, produce pixel velocities, and supply ordinary depth to NVIDIA and reversed depth to FidelityFX.
Keep the game colour before the HUD. Frame generation is independent of upscaling. Count only successful
presenter dispatches matched to submitted raster frames. Camera motion and depth are available for
every scene. The game does not provide individual bone velocities. A change in depth or luminance at
the predicted point reduces the contribution of stale samples. Fast independent motion can still leave
trails.

## Restoring the scene

The [client controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua.md)
waits for the submitted mode, snapshots the current map's lighting and visibility controls, then
gives Source its own sky and culling. The renderer keeps the map's immutable water coverage before
RTX Water releases its meshes and returns the original materials. The package's fixed-function
`Water_DX60` was flat even with reflection and refraction enabled. A screen-space reflection now
uses the original view only on mapped water at the measured surface depth. Off-screen scenery can
only be approximated.

The [studio hook](../../packages/fixes/licenses/oversized-skinning/raster-lighting/README.md) accepts
the engine's lighting decision for props. Pause the first-person shadow copies, light updater and
flashlight replacement. Camera and geometry safety checks continue to run. Return the exact saved
settings before resuming tracing. Wait for several rendered frames and at least 0.55 seconds before
enabling Source shadows. Cancel pending work on a reversal or shutdown. On the next map, let sky and
water initialise before applying the session choice to that map. Only a transient preference crosses
a level change. VR and a traced poster keep exclusive use of their renderer.

## Checks

Use the [offline cases](../../tools/tests/test_renderer_switch.py.md) and the
[real control test](../../tools/qa/renderer_switch_probe.lua.md). Compare the same camera in an
unmodified game, a Source view in the running package, and the restored traced view. Verify the map
skyline, a rigid prop beside a character, the shoreline, HUD text and weapon. Exercise both upscalers
with and without interpolation, a menu left open, rapid reversals, icon generation and a level change.
The [handover](../handover/renderer-switch-report.md) records the evidence and the limitations.
