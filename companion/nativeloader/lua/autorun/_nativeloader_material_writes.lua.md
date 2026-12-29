# _nativeloader_material_writes.lua

Gives materials back what Lua wrote on them, after RTX Remix and Vanilla (Source) changed places.

**Why.** (ADR 0633) A switch makes Garry's Mod read every material again, from its `.vmt` file or from the values it was
created with (`ReloadMaterials`, [ADR 0599](../../../../docs/decisions/0599-source-materials-on-the-live-device.md)). Whatever Lua wrote
since then is gone: the picture in a weapon's scope, a text screen, a tint, an edited map surface, a chosen blood colour, a
remaster's textures. An add-on writes most of these once and never again.

**How it works**

- [`_nativeloader_guard.lua`](_nativeloader_guard.lua.md) already stands in front of every `IMaterial` setter in RTX
  sessions. It reports each write it lets through, with the file of the caller, to `NativeLoaderRenderGuard.MaterialWritten`.
- The last write of each value is kept per material (by name, so that several Lua objects of one material count as one), for
  up to 16,384 materials. A write costs some table lookups and assignments, and makes no garbage.
- **Vectors and matrices are kept as copies.** Many scripts use one vector for all their materials, and a reference would
  give each of them the last colour.
- [`nativeloader_renderer.lua`](client/nativeloader_renderer.lua.md) calls `NativeLoaderRenderGuard.ReplayMaterials(traced)`
  in the frame in which the engine has made the materials, before anything of it is drawn, and before
  `NativeLoaderShaderChanged`. The writes are repeated in the order they were made, below the guard's own checks, which they
  passed the first time. One that fails does not stop the others.
- **Values made for path tracing stay out of Source.** Match the fixes and water directories, specific weapon patches
  and entity files, and remasters with both an autorun and a map script. Site 19 has one named autorun. Other scripts,
  including ordinary filenames containing `rtx` or `remix`, keep their edits in both views. A write without a caller
  path is shared.
- **Of `$flags` and its three relatives only the bits that Lua changed come back.** Each shader sets bits of its own there
  when it loads, and the two families set different ones. The shared and combined copies accumulate changed bits
  separately. A different setter, including `SetUndefined`, discards earlier mask data. Each replay protects both
  conversion and the setter call, so one failure is counted without interrupting restoration.
- **One of the fixes is left out**: `cl_fix_solid_color_materials.lua` paints a texture for each solid colour, and the fixes'
  material pipeline has it paint and bind them again after every return. With one of them in place already it would not see
  that it has to.

**Inputs and outputs.** Nothing to call and nothing to set. It needs an RTX start, the render guard and an engine guard that
can switch (`nlengineguard.SourceShadersV1`); without any of these the file does nothing. `NativeLoaderRenderGuard.materialWrites`
holds the last replay's counts: `materials` known, `replayed`, `failed`. No exit code.

**Side effects.** Holds the values it saw, so a texture that an add-on set on a material stays referenced until the map
changes, as the material itself does. That is also what makes it safe to write one again: each texture object of the game's
Lua holds a reference, so the reload, which frees what nobody holds, leaves the texture alone. Nothing is written to disk.

Not covered: values that native code wrote, and pictures painted into a render target where the engine guard cannot keep the
textures through a switch.

Tests: [`test_material_writes.py`](../../../../tools/tests/test_material_writes.py.md); the guard's reports in
[`test_render_guard.py`](../../../../tools/tests/test_render_guard.py.md).
