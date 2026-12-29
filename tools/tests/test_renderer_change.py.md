# test_renderer_change.py

Checks what a live change of the renderer asks of the RTX fixes' native module, the fixes' native patch
[renderer-change](../../packages/fixes/licenses/oversized-skinning/renderer-change/README.md): the hold the engine guard calls
around the engine's reload of all materials, what the module lets go of and what it keeps, and its skinning hooks beside
Source's own shaders.

```powershell
cd tools; python -m unittest discover -s tests -p test_renderer_change.py -v
```

- **The patch** (`PatchFiles`): its complete files are its after side by blob id, and with the patch taken off its before
  side; while it is the last patch, `tools/ci/pins.json` records the tree its README names. In the newest sources:
  - the worker's end is announced with the lock it holds while it looks for it (a race too rare for a run to show);
  - the PBR processor's worker asks the engine for no material, and no source starts more than one thread;
  - the Lua functions and the PBR work that answer with a material's hashes also give those from before the change;
  - `r_forcehwskin` is read behind the question which shaders draw, and `r_forcehwlight` leaves Source's lighting alone;
  - sampler and texture stage states are set in one place, for an eye's draw, and the net under the eye shaders is there.
- **The regressions** (`Regressions`; Windows with the VS 2022 Build Tools) lay out the sources as the patches up to this one
  leave them, and without it, and compile:
  - `material_hash_lookup_test`, `render_thread_vars_test`, `cache_walks_test`, `eye_texgen_state_test` and
    `source_draws_test` (`/W4 /WX`). The last one runs functions cut from `HardwareSkinningHooks.cpp` and
    `modelload_fixes.cpp` as they stand, the draw hook among them. It draws eyes under path tracing and then Source's own,
    beside a shader API that keeps its own account of the device as the engine's does, a sampler that is off included.
  - `renderer_change_test`: the module's own `d3d9_texture_tracker.cpp`, `material_pipeline.cpp` and `auto_categorisation.cpp`,
    the worker thread included, in a made-up engine. The test writes the SDK's header names that lead to it. Ten scenes on the
    main thread and with a render thread; `limit` waits ten seconds, beside the others. `race --without-hold` has to fail:
    the worker meets the engine's reload.
  - The tracker before this patch and with it in draw-cost's made-up engine: the same over 16 histories of 20,000 draws. The
    tracker no longer looks into a material's file a second time when a hash arrives. The test makes that question silent on
    both sides, and everything else has to be the same.

Reads only this repository; the C++ checks write and remove scratch folders under `out\tmp`. Exit codes: unittest's.
