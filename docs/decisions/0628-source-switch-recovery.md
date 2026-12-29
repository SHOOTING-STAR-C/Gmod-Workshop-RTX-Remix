# 0628. Restore map and UI materials and prime frame generation

28 December 2026 UTC. Accepted with pull request #64 and corrected in its review.
Follows [0599](0599-source-materials-on-the-live-device.md),
[0600](0600-agency-renderer-handoff.md) and [0601](0601-main-menu-material.md).
See [field measurements](../RESEARCH.md#the-4k-renderer-switch-28-december-2026-utc).
Which remasters take part and what they get back is now in
[0643](0643-the-order-and-the-limits-of-a-switch.md) and
[0633](0633-lua-material-values-survive-a-switch.md).

## Restore materials before the first RTX frame

The convars can all match their starting values while the scene has lost the
textures assigned to its materials at runtime. Source rebuilds those materials
for each shader family. The render guard writes again what Lua had written on them
(0633). A component that builds something of its own, such as a texture, makes it
again once the fixed material family is available.

- The [client controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua)
  matches the active remaster's registered engine-settings callback, its owner
  and its saved-settings table. It uses the remaster's stock flag during Source
  rendering. The older BRRTX implementation has no such mode and is excluded.
  The owner keeps its own meshes, lights, saved choices and hooks.
- A remaster has a short-lived settings timer. Construct's and Flatgrass's can reapply
  remaster textures during Source rendering. Suspend it only when running and
  confirm the negative remaining time. On return, release only a pause made by
  this controller. Reapply the remaster's own settings and categories even if
  the timer has already expired. Its texture bindings come back with the render
  guard's writes. Never write on world materials during map exit.
- The [material fixer](../../packages/fixes/garrysmod/garrysmod/addons/remixbinary/lua/remixlua/cl/cl_rtx_material_fixer.lua)
  reuses its VGUI fixups at the live return event when the player has enabled
  them. The scan of the particle and effects folders stays at the map's start, or
  at the first return of a map that began in Source
  ([0635](0635-what-a-path-traced-session-does-not-hold.md)).
- On a switchable start the [menu](../../companion/nativeloader/lua/nativeloader/menu/loading_status.lua)
  asks the game's slideshow for a fresh image once after the initial material
  change. Skip the request while loading or in a map.

## Begin interpolation with a continuous scene

The first valid traced view can immediately precede swapchain recreation.
[Patch 0216](../../runtime/patches/0216-Require-consecutive-scene-copies-before-generating-G.patch)
uses the [HUD-less handoff](0223-frame-generation-gets-the-frame-before-its-ui.md)
to check the current frame and the preceding in-flight slots. Without these
copies GMod presents just the rendered image. A frame with anti-aliasing (MSAA) has
its copy too, with one sample ([0642](0642-sources-finished-picture-and-its-memory.md)).
With two slots this costs two generated-frame batches at a fresh start. A gap or a
new copy starts the check again. The first eligible batch explicitly resets
interpolation history.
The presenter rechecks that the current copy still exists when it consumes
the request. The user setting, DLSS upscaling and FSR paths are unchanged.

This avoids feeding world motion to UI-only pixels during an incomplete
handoff. One quiet first-frame GPU loss motivated the startup guard.
Successful subsequent launches do not prove a driver-level cause.
