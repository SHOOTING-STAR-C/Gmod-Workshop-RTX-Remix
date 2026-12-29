# render_core.lua

The common part of the RTX fixes' custom renderers (`rtx_custom_render`, "Performance Mode"): it runs their hooks through
one function per event, spreads the building of meshes over frames, limits the Lua collector's work in a frame, and is the
only place that sets `rtx_patch_skip_world_draw`, which stops the engine's own drawing of the world.

Source draws the map itself, with its light. While it does, every event with "Draw" in its name is off, so no custom mesh
is drawn and none is built, and the engine draws the world. The return adds the events again, also those of a renderer
that registered in the meantime, and unfinished work goes on. On a map that starts in Source the events go once all
scripts have loaded (`Initialize`), before the first picture.

No files, no exit code. Tests: `tools/tests/test_entity_draw.py` (the collector), `tools/tests/test_fixes_switch.py`
(`renderers`).
