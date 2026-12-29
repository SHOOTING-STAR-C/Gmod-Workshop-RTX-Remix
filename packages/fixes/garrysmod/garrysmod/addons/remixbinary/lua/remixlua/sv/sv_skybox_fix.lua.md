# sv_skybox_fix.lua

Server script of the RTX fixes, run when a player joins. Path tracing cannot use the shader of GMod's painted sky, so a map
with `sv_skyname painted` gets the drawn sky `sky_day01_01`, except gm_construct, gm_construct_rtx and gm_flatgrass, whose
sky the package makes itself. This is the same whether or not the game can switch to Source.

Where it can, a map whose sky was replaced has a one-second timer. It gives the painted sky back while Source draws and
takes the drawn one again after the return. A sky that somebody has chosen since then stays. Other maps have no timer.

In a start without the game's shaders (the engine guard has no `SourceShadersV1` then) nothing draws the painted sky on any
map, so the three exceptions get the drawn sky too. No files, no exit code. Test:
`tools/tests/test_fixes_switch.py` (`sky`).
