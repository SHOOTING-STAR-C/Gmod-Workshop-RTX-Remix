# renderer_switch_probe.lua

An in-game check for the [renderer switch](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua).
Use the [PoC session driver](../poc_session.py.md) on the test desktop, under the shared PoC lock, with
a fresh, allowlisted package on Sandbox's `gm_construct`. Add
`--lua tools/qa/renderer_switch_probe.lua --lua-shots 120 --hide-hud --addons`. The test expects a
single-player start with RTX on. It uses the actual Start here and Common Remix settings controls,
four rapid changes, both console commands and a real spawn icon rebuild. The icon may enter the game's
usual thumbnail cache. The script uses the current upscaler and frame generation choices unchanged.

The script logs `NL_RASTER` samples and eight `NL_SHOT` requests. Require `NL_RASTER_PASS`,
`NL_SHOT_DONE`, normal exit, restored settings and no Lua error. `NL_RASTER_FAIL`, a missing marker or
a timeout is a failure even when the driver exits zero. The script itself has no process exit code.
It finishes with RTX on. Review the screenshots and correlate generated frames with `[Source raster]`
in `remix-dxvk.log`. Run [the menu pixel check](renderer_menu_pixels.py.md) on
the saved directory. Both a working checkbox and a confirmed shader pair were
observed with an empty spawn menu on the first SM3 build.

The probe checks both the installed shader family and the real shader names returned for the
wall and drum. In Source it checks DX9 water and the normal textures on concrete, metal and water.
Allow time for material refresh on each pass. Compare with `world draw with VS 3.0 and PS 3.0`
in the runtime log. Hardware capabilities alone cannot establish which shaders drew the frame.

On the default profile every settled Source sample must have both `programmable`
and `observed_sm3` true. Both must be false on each settled RTX sample. This probe
targets level 95. A lower level explicitly selected by the player can legitimately
use DX9 shaders without an SM3 pair.

On RTX samples the probe reads both solid VGUI brush textures if `rtx_fixgui`
is on. On Construct and Flatgrass with the remaster mounted, it checks the
actual texture slots, sky visibility and map timer on both sides of the switch.
For the separate console overlay check, open the console without Q underneath
and inspect the output pane with [the console pixel check](renderer_menu_pixels.py.md).

The default profile also checks the submitted Source input size against the display,
requires single-sample targets throughout, and verifies the model decal preference
on return. When there is live water, the same plane and tracked contacts must survive
with all traced material overrides released in Source.
