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
