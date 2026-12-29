# 0641. The RTX fixes rest while materials are made, and leave Source's draws alone

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** The RTX fixes' native module, its patch
  [`renderer-change`](../../packages/fixes/licenses/oversized-skinning/renderer-change/README.md), package only.
- **Goes with** [0634](0634-textures-stay-through-a-switch.md) and [0640](0640-rtx-does-not-depend-on-the-switch.md).
- **Changes** the last point of [0513](0513-what-the-texture-tracker-costs-a-repeated-draw.md): the module no longer
  sets two samplers before every group of a model.

## Context

- **A crash.** Two runs that asked for Source again right after the return to RTX ended with exit code 1. Both left a
  dump of the same fault, in the material system at `materialsystem.dll+0x4b44d`. The module's worker thread asks
  materials for their shader's name, and the engine sets up a material that is not set up on whichever thread asks.
  During the reload none is set up, and the engine's own lock is out of use because the render thread is off. In a test
  program with the game's own library 46 of 46 runs with a busy worker crashed, and 7 of 7 with a resting one did not.
  The controller's wait for a traced frame ([0599](0599-source-materials-on-the-live-device.md)) had only made it less
  likely.
- **A full set of textures more with each switch.** The texture tracker keeps a reference on every texture it has seen.
  One round trip at 4K with one imported character went from 554 textures and 507 MB to 992 and 1,158 MB.
- **Hooks made for path tracing drew in Source too.** Groups of 32,768 vertices or more were torn apart, eyes showed
  pieces of a second iris, and every model with a software mesh file was skinned on the processor.

## Decision

1. **A hold, exported as `nl_rtx_fixes_material_hold_v1`.** 1 waits for the material the worker has in hand, keeps it
   from the next one, and answers 1. When that takes over ten seconds it answers -1 and holds nothing, and the guard
   asks again in a later frame. 0 lets the worker go on. The guard holds around each reload and looks the export up each
   time, because the module comes and goes with the client's Lua.
2. **The hold lets go of every Direct3D texture.** What is known by name or by hash stays: the materials of the map,
   categories, decals, the hashes each material was seen with.
3. **The worker never sets a material up.** Off the main thread it gets only materials that are set up already, a part
   of a material page only with its page.
4. **Source's draws are Source's.** A draw with a vertex program bound keeps the engine's vertex layout. While the game
   draws with programs there is no bone upload of the module, `r_forcehwskin` and `r_forcehwlight` count as 0 and models
   use the mesh files the engine asked for.
5. **An eye's sampler and texture stage states are on the device for the eye's own draw alone.** The draw hook puts back
   what the engine had there, because the engine's shader API sends only what differs from its own account and never
   asks the device.

## Alternatives considered

- **Stopping the worker for the reload,** as the module's own clean-up does: that drops its queue, and a texture that
  stays on the card is never looked at a second time.
- **The clean-up of a map's end** (`ClearMapState`): it also forgets the world's texture names, which Lua sends once a
  map.
- **A longer wait in Lua:** nobody knows how long the worker needs on a large map.
- **Reading the states at the eye shader's request:** a sampler that was off before the eye gets its texture's modes
  after that, so the second iris stayed in some orders of draws (4 of 32 in a run with the game's own code, 16 of 32
  before, none now).

## Consequences

- The guard and both fixes modules ship together. With an older fixes module the switch still works, but the console
  says that these fixes do not rest, and the crash stays possible.
- RTX saves eight device calls for each group of a static model, and an eye's draw takes 12 to 24 instead of 28. A
  model's texture that is made not to repeat now does not on every copy of a prop; copies drawn one after the other
  repeated it. Scrolling and scaled textures do not change.
- The tracker reads a new picture's material file once instead of twice while a frame is drawn: 244 instead of 414 times
  at a start of the made-up world with 108 materials.
- One more question to the device for each strip of a group of 32,768 vertices or more.

Tested without the game: the module's own tracker and worker against a made-up engine (288 runs), the tracker before and
after over 48 random histories without a switch (the same, except that a new picture's material file is not read a
second time), the skinning functions on a device that counts, and the built modules beside the game's own code for
binding textures. No game has shown that the crash is gone.
