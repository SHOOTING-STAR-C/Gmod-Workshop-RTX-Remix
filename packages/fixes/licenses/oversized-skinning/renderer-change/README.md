# A live change of the renderer

[renderer-change.patch](renderer-change.patch) follows [fsr-quality](../fsr-quality/README.md) in both fixes clients. The
`source` tree changes from `7b729e43634697bec851114183001abf402d740a` to `8cc6da8da72b6260368c5725b35c78e4ef8b58f9`.
[CI pins](../../../../../tools/ci/pins.json) · [Licence](../COPYING)

When the player changes between path tracing and Source's own shaders, the loader's engine guard selects the other shaders and
has the engine make every material again (`IMaterialSystem::ReloadMaterials`). Four things in this module did not go with that.

## The hold

The material pipeline's worker thread asks engine materials for their shader's name. The engine sets up a material that is not
set up on whichever thread asks that, and its reload has just taken all of them apart, with its own lock out of use because
the render thread is off. Two threads then set up one material, and the game crashes.

```cpp
extern "C" __declspec(dllexport) int nl_rtx_fixes_material_hold_v1(int hold);
```

| `hold` | What happens | Answer |
|---:|---|---:|
| 1 | Waits until the worker is done with the material in hand and keeps it from the next one. Lets go of every Direct3D texture this module holds; the hooks take none until the hold ends | 1 |
| 1, but the material in hand takes longer than ten seconds, or the call comes from inside one of the tracker's walks over its cache | Nothing is held | -1 |
| 0 | The worker goes on, the hooks take textures again. Allowed without a hold | 0 |
| anything else | Nothing | -1 |

For the caller:

- Call it on the game's main thread, between two frames, 1 before the reload and 0 after it, on every way out. Only the answer
  1 allows the reload. After -1 leave the materials alone and ask again in a later frame.
- The render thread may still have draws queued at that moment. What they bind is not taken.
- Holds are not counted: 1 may be asked for again, and one 0 ends all of them.
- Look the export up in `gmcl_RTXFixesBinary_win64.dll` and `gmcl_RTXFixesBinaryMain_win64.dll` for each change. The game
  frees the module with every client Lua state. Before the module's start and after its end both calls answer 1 and 0 and do
  nothing.

**The wait ends.** The material in hand needs files and the locks of the tracker, the categoriser and the renderer's API. The
render thread takes the same locks, for a moment each, and needs nothing of the main thread while it has one. The main thread
has none of them, and between two frames not the engine's lock on its materials either. The hold does not take the pipeline's
own lock. The worker does not come to the engine's lock at all: off the main thread `RenderThreadVars::FindMaterial` now
answers only a material that is set up, and a part of a material page only when its page is too. So the worker never sets one
up.

**A hold that nobody ends** does not keep the module from its end: the worker looks for the end first, and the next start
begins without a hold. The end is now announced with the worker's lock taken. A worker on its way to sleep could miss it
before, and the main thread then waited for good.

**No other thread asks the engine.** The PBR processor has a worker too. It gets what the main thread has read from a material
(`PumpSnapshots`) and works on files and hashes.

## What the module lets go, and what it keeps

The texture tracker holds each texture it has seen, so a change left a complete set of the old ones in memory. With the hold it
lets go of everything it holds or knows by a texture's address: its cache, the names of the textures behind the addresses, the
lists of textures whose hash or category is not known yet, the pipeline's two queues and the categoriser's list. An address
can come back with another texture.

Everything known by name or by hash stays: the materials of the map, categories, the world's list, decals, and the hashes each
material was seen with ([material_hash_lookup.h](source/material_hash_lookup.h)). Such a hash is kept without a texture until a
draw brings it again. Until then `RemixMaterial.GetTextureHash`, `GetAllTextureHashes`, `FindMaterialByHash`,
`MaterialPipeline.GetTextureHash` and PBR work that is under way still have it, and the revision Lua watches does not move.
The hash itself is the renderer's; asking for it computes nothing. All of this holds as well when the engine keeps its
textures and the same addresses come back.

Whether a material is a decal is asked of its file, on the render thread and in the middle of a frame. After a change every
picture is new to the tracker, but a material that was drawn before is not asked again. And in every session it asks once for a
new picture. Until now it read the same file a second time when that picture's hash arrived.

## Source's own shaders and the skinning hooks

The hooks exist for path tracing, which draws models with the fixed-function pipeline.
`HardwareSkinning_DrawnByPrograms()` asks the game's hardware configuration whether models are drawn by vertex programs. The engine
guard answers it by the shaders that are selected.

- **Large meshes.** A group of 32,768 vertices or more got plain bone indices (`UBYTE4`). Vertex programs multiply what
  `D3DCOLOR` gives them by 255 and read bones far behind the last: the model was torn apart. A draw with a vertex program bound
  now keeps the engine's declaration, whichever renderer is active. With programs there is also no bone upload and no strip
  certificate, and the engine's lighting stays. What stays is the closed software path: `mat_softwareskin` can still be on in the
  frames around a change, and the engine's static draw takes that path without its vertex limit.
- **Eyes.** The fixes' eye shaders need the iris projected on the second texture stage, clamped, and a white that repeats. The
  module set this on the device at a shader's request, and set two stages and samplers to fixed values after every eyeball and before
  every static group of a model. The engine's shader API never asks the device: it sends a state only when that differs from
  what it sent last. So a sampler that was set to repeat behind its back stayed like that for the next clamped iris, and after a
  change of the renderer Source's own eyes showed pieces of a second one. Now the device has an eye's states for the eye's own
  draw and nowhere else ([eye_texgen_state.h](source/eye_texgen_state.h)): the draw hook reads what is there, sets what differs,
  draws and puts the engine's states back. Reading them earlier, at the shader's request, would miss a sampler that was off
  before the eye. Its texture's modes are sent after that, just before the draw.
- **`r_forcehwskin`, `r_forcehwlight`** and the software mesh files (`.sw.vtx`) are path tracing's. With Source's shaders the engine
  builds its own meshes from the file it asked for, lights them as it decides and skins on the graphics card. It reads the
  files again at each change.

**What path tracing gets.** Eight device calls less for each static group of a model, and 12 to 24 instead of 28 for an eye's
draw. An eye is drawn with the states it had before. One difference can be seen: a model's texture that clamps now does so on
every copy of a prop. Copies that were drawn one after the other repeated it.

## Checks

The [offline test](../../../../../tools/tests/test_renderer_change.py.md) compiles the module's own sources without the game:

| File | What |
|---|---|
| [renderer_change_test.cpp](tests/renderer_change_test.cpp), [renderer_change](tests/renderer_change/engine.h) | Tracker, pipeline with its worker, and categoriser in a made-up engine: changes with new, kept and mixed textures, a busy worker, every list of waiting textures, files read in draws, a hold that is never ended |
| [source_draws_test.cpp](tests/source_draws_test.cpp) | The skinning hooks' functions, the draw hook among them, cut from their source, on a device that counts what it is asked and told. Eyes under path tracing, then Source's own, with the engine's shader API as it keeps its account |
| [eye_texgen_state_test.cpp](tests/eye_texgen_state_test.cpp) | An eye's states for its draw and the engine's after it, whichever of them differed |
| [render_thread_vars_test.cpp](tests/render_thread_vars_test.cpp) | Materials off the main thread: only one that is set up, a part of a page with its page |
| [material_hash_lookup_test.cpp](tests/material_hash_lookup_test.cpp) | The hashes that outlive their textures, against a full search |
| draw-cost's [tracker_world_test.cpp](../draw-cost/tests/tracker_world_test.cpp) | The tracker before this patch and with it does the same while the renderer stays |

## Built modules

Built with `tools/ci/build_modules.ps1 -Only fixes,fixes-classic` at the recorded settings of the
[optimised build](../optimised-build/README.md):

| Module | Bytes | SHA-256 |
|---|---:|---|
| gmcl_RTXFixesBinary_win64.dll | 2,009,088 | `765401ac50a39e6884fd8007167144f8c201b19bc13c6923ce54930df0c2aaca` |
| gmcl_RTXFixesBinaryMain_win64.dll | 2,000,896 | `fe653c1f344e8decfedea89419dda85e48b3635e1092c4fc5bbdc4de7f9cce42` |
