# cl_rtx_misc.lua

Owns client proxy creation/removal and the generic model draw fixer. The fixer leaves procedural
shards, the player proxy and entities marked RTXCustomDraw alone, preserving their material
and bone rendering. Ordinary entities retain the existing lighting/submaterial fixes. The fixer runs
for every draw of every entity, so it asks the metatables directly, keeps each entity's changed
sub-materials for up to half a second and makes no garbage. Proxy
switches are archived client convars; this script never writes Remix user.conf. Source sidecar
excluded from deployed Lua scripts by package_fixes.py. Tests:
`tools/tests/test_entity_draw.py`.

## Live renderer choice

During Source rendering the model override forwards the original draw flags and the renderer uses
engine lighting. Spawn icons leave this choice alone. The existing `rtx_toggle_raytracing`
command uses the package controller when available and keeps its own toggle with older packages.

The studio hook keeps whole-entity and per-slot material overrides in both families. In Source
it uses the original studio flags and lighting. The render guard retains client-only assignments
whose network getter is empty. Planar mirrors stay on the engine's normal brush draw. Halo
submission is controlled in the remove-halo add-on.

Client-side RTX entity lighting, overrides and local shadow helpers. During an ordinary
first-person colour pass the generic draw hook skips the local body, current world weapon
and its own WMEnt. Depth, other cameras, render targets and the viewmodel pass retain
their normal behavior. Hands, viewmodels and the private shadow helpers own their draws.
The RTX add-on includes this script. No standalone command or exit code.
