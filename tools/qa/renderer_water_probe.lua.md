# renderer_water_probe.lua

Run the [PoC driver](../poc_session.py.md) on the hidden desktop under the shared
lock. Use a clean single-player Sandbox session on `gm_construct`, a DX95
package with native water and the default quality settings. For a 16:9 test use
`--width 1280 --height 720 --addons --hide-hud --screenshots 0 --settle 1`
and `--lua tools/qa/renderer_water_probe.lua --lua-shots 155`. Before the probe
send `hideconsole`, `sv_cheats 1`, `noclip`, `setpos -512 3398 -80` and
`setang 24 90 0` with separate `--console` arguments so that the lake is in view.
Use a fresh map with no other player, custom view hooks or camera argument.

The client pins the view and injects pressure into the solver without calling
the splash effects. It switches to Source, RTX, Source and finally RTX,
checking the water plane, contact table, shader selection and a grid of
361 height samples. This changes the current single-player scene. It writes
no preferences or files of its own and has no process exit code.

Require 13 `NL_WATER` records, 13 captures, `NL_WATER_PASS`, `NL_SHOT_DONE`,
normal exit, restored settings and no Lua errors. A missing marker, a timeout
or `NL_WATER_FAIL` fails the run. Run the [pixel check](renderer_water_pixels.py.md)
and compare the ring positions and reflected building on the two Source visits.
