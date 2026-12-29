# entity_draw_harness.lua

Runs two files of the RTX fixes without a game, against stand-ins for the engine:

`luajit entity_draw_harness.lua <scenario> <file> [seed]`

| Scenario | File | Checks |
|---|---|---|
| `draws` | `cl_rtx_misc.lua` | The engine calls of one draw and their order; a changed model at once, a changed sub-material within half a second; a function another add-on gave players of their own; no garbage and no frame that reads every entity's slots again |
| `switch` | `cl_rtx_misc.lua` | What each entity draws with on the way to Source and back: an add-on's own draw, a brush, a lamp that clears its draw itself, entities that appear in Source, a draw its owner replaces there, a map that starts in Source; a traced draw asks the render guard for nothing; the vertex lighting setting acts on a card with shaders; halos pass only with the DX9 shaders and are wrapped once; `rtx_fixnow` leaves Source alone, and `rtx_experimental_manuallight` turns the map's light off for path tracing only |
| `trace` | `cl_rtx_misc.lua` | Nothing: prints every engine call of a random session (`seed`), to compare two versions of the file |
| `collector` | `customrender/render_core.lua` | 4,000 frames with 60 KB of garbage each: a collection begins about every 8 MB, not every frame; the heap stays bounded |
| `collector_off` | same | `rtx_rendercore_gc_step 0`: no forced step |
| `collector_old` | same | Without `newproxy`, which tells when a collection ended, every frame steps as it did before |

Entities are userdata whose metatables answer for the type first, as in the game. Prints `PASS <scenario>`; exit code 1 and
the failed check otherwise. Reads the file it is given, writes nothing.

The Source case checks that whole and per-slot materials survive with the ordinary studio flags, including a client-only glass assignment.

The draw test includes opaque and translucent world passes, the viewmodel boundary,
a second player, active weapons, other cameras, reflections, depth and render targets.
