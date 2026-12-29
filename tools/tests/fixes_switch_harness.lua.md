# fixes_switch_harness.lua

Runs scripts of the RTX fixes (`packages/fixes/garrysmod/garrysmod/addons/remixbinary/lua/`) under LuaJIT through a change
of renderer: from path tracing to Source and back, as the companion's controller does it. The game is a set of stand-ins:
hooks (their order can be reversed), timers with a clock, console variables, materials, entities. A change of renderer
makes every material anew, so the stand-in drops everything Lua has set on one. The companion's real
`_nativeloader_material_writes.lua` then writes it again, behind
[material_writes_double.lua](material_writes_double.lua.md).

`luajit fixes_switch_harness.lua <scenario> <file>...`

| Scenario | Files | Checks |
|---|---|---|
| `mirrors` | `remixlua/sv/sv_remove_entities.lua` | The host's renderer affects the host alone. Guests see mirrors unless they report path tracing. This covers a late join, a new mirror, malformed and repeated reports, a dedicated server and a map without mirrors. |
| `sky` | `remixlua/sv/sv_skybox_fix.lua` | A painted sky is replaced while tracing, except on the maps with their own; Source gets it back; a sky chosen meanwhile stays; without the switch every map is treated alike; other maps have no timer |
| `markers` | `remixlua/cl/cl_map_markers.lua` | The anchor cube is drawn while tracing, never in Source, also on a map that starts there |
| `weapons` | `remixlua/cl/cl_fix_bft_materials.lua` | Source gets a weapon's own materials and slots back, or what the server set; the return has them fixed, also of a weapon that appeared in Source or a moment before it, and on a map that started there |
| `viewmodels` | the same, `remixlua/cl/cl_material_pipeline.lua`, `remixlua/cl/cl_viewmodel_materials.lua` | Twenty weapons drawn before a switch: the frame of the return reads no texture file, the next ones those of the weapon in hand; one that is not held keeps its fix; a material first met in Source gets its fixes and category; what a fixer paints is painted again, for the weapon that stayed in hand and for another one when it is drawn; nothing happens in Source |
| `particles` | `remixlua/cl/cl_rtx_material_fixer.lua` | Only a material whose file names no base texture is opened, and fixed; Source gets it back; the return has the fix without another scan; a map that starts in Source is scanned on its first return only, whatever is typed before |
| `lamps` | `entities/gmod_lamp.lua` | In Source a lamp has Sandbox's glow and a projected light with its place, colour, limits and texture; the light goes with the lamp, its switch, its owner's own projected light and the return; tracing does nothing for it |
| `lights` | `entities/gmod_light.lua` | The same for the light's glow |
| `projected` | `cl_remix_projectedtexture_wrapper.lua` | A light that Lua has updated once is updated again when Source's shaders are there, the game's own ones too, and none that is not set up yet or was removed |
| `renderers` | `remixlua/cl/customrender/render_core.lua`, `autorun/cl_rtx.lua` | With `rtx_custom_render 1` Source draws the map itself: no custom mesh is drawn or built, props, terrain and grass are shown, the world is not skipped; the return has all of it again, or the setting if it was changed meanwhile. The same on a map that starts in Source, where both files load before anything says so |
| `progress` | `remixlua/cl/customrender/cl_build_progress.lua` | The progress box is away while Source draws |
| `grass` | `autorun/cl_rtx.lua` | Grass reaches 2048 units while tracing and as far as the game wants in Source; a map's smaller distance and one the player has typed in stay |

Of `cl_rtx.lua` it runs only the parts about `rtx_custom_render` and the grass. Prints `PASS <scenario>`; a failed check is a Lua error
(exit code 1). Reads the files it is given and writes nothing. Run by [test_fixes_switch.py](test_fixes_switch.py.md).
