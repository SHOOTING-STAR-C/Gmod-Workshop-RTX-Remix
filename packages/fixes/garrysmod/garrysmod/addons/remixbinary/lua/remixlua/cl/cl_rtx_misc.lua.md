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

The draw fix keeps whole-entity and per-slot material overrides in both renderers. In Source it uses
the original studio flags and lighting. Client-only models can have empty network getters even
after an add-on sets a material. Both renderers use the guard's saved bindings for those models.
The sub-material cache records the entity index check on refresh, so a traced networked prop
needs no extra engine call or guard lookup. Mirrors stay on the engine's normal brush draw.

An entity with a draw of its own, and every brush entity, gives the fix up while Source draws and gets
it back on the return. An entity that appeared in Source gets it then too. An owner that has changed or
cleared its own draw in the meantime keeps its choice, as it does without a switch.

Halos need GMod's shaders. `halo.Add` passes them on only while the DX9 shaders are active
(`NativeLoaderDX9Active`), also when another add-on has replaced it. The vertex lighting settings act in every
traced frame, whatever shaders the card has. The experimental `rtx_experimental_manuallight` turns the map's
light off (`mat_fullbright`) while tracing only. `rtx_fixnow` does nothing while Source draws.

Client-side RTX entity lighting, overrides and local shadow helpers. During an ordinary
first-person colour pass the generic draw hook skips the local body, current world weapon
and its own WMEnt. Depth, other cameras, render targets and the viewmodel pass retain
their normal behavior. Hands, viewmodels and the private shadow helpers own their draws.
The RTX add-on includes this script. No standalone command or exit code.
