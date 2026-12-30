# cl_flashlight.lua

The MMD flashlight: a light that follows the add-on's camera (the camera path, the third-person dance view, else the
player's eyes), with uniform lighting, aim at the character, colour temperature, a rim light and presets
([ADR 0209](../../../../../docs/decisions/0209-the-dance-lights-uniform-lighting-and-options.md)). Its settings are the
client variables `mmd_vmd_npc_flashlight_*`; `MMDVMDNPC.BuildLightingControls` builds their page in the tool and in the
RTX Remix tab ([ADR 0381](../../../../../docs/decisions/0381-the-mmd-flashlight-in-the-rtx-remix-tab.md)).

**Which light.** While RTX Remix draws the map, a sphere light of the Remix API with a cone. In a game without Remix, and
while Source draws the map of an RTX game (`NativeLoaderRasterActive`), the game's own projected texture, made with the
game's function: the RTX fixes' one would put a Remix light beside it. The renderer is asked in every frame in which the
light is on. A change takes the light of the other kind away and makes the new one in the same frame, so there is never a
second light. The settings are the same for both. A projected texture fades with the distance, a Remix light with its
square: at the same Brightness the first is the darker one near by and the brighter one far away.

Lights are removed when the light is off, when nothing is there to follow, on a Lua refresh and at the end of a map. Console
command: `mmd_vmd_npc_flashlight_toggle`. No files, no exit code. Test: `tools/tests/test_lights.py`.

**Cast RTX shadows** (`mmd_vmd_npc_flashlight_shadow_focus`, off by default) moves a centred beam 18 units right
and 8 up at a half-angle of 25 degrees or wider. A short hull trace limits the displacement at walls.
A nonzero right or up offset places the light manually. The beam uses a smaller source with higher
radiance for the same light at a distance. Switch this off to restore the wide light. The Source renderer
and rim lights keep their own settings.

The RTX angle settings `mmd_vmd_npc_flashlight_angle_yaw` and `mmd_vmd_npc_flashlight_angle_pitch` range from -45 to 45 degrees.
Positive angles turn right and up relative to the camera. At zero the shifted light aims at the visible surface
under the crosshair. Over open sky the beam is parallel to the view. Manual positions keep their own axis.
Turning off Cast RTX shadows restores the broad source. The angle controls still work in that mode.

When Aim at character has a subject, both sliders adjust the light relative to that body point. The separate
Cast shadows in Source checkbox only controls the projected texture.

A close prop can lie in the crosshair even when the shoulder passes beside it. The automatic
position leaves room for the focused sphere at the visible face, even with a forward offset.
The wall check uses the focused radius plus one unit, with a minimum of four. While
the game cannot check clearance, the light stays at the eye. A missing sight trace clears
the previous target and missing brightness samples are ignored.
