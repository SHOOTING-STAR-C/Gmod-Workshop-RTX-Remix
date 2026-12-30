# cl_remix_flashlight.lua

Client component of the Remix flashlight. Loaded by the RTX fixes. It follows player and
network flashlight changes, positions the lights and supplies the flashlight settings panel.
The Source renderer keeps the player's engine light visible and pauses updates to the extra
Remix light. It restores a hidden engine light even on a frame that crosses the switch.
Side effects include light updates, network messages, local sounds and client settings.
No separate process or exit code.

**Sharper RTX shadows** (`rtx_flashlight_shadow_focus`, on by default) moves a centred beam 18 units right
and 8 up at a half-angle of 25 degrees or wider. A short hull trace limits the displacement at walls.
A nonzero right or up offset places the light manually. The beam uses a smaller source with higher
radiance for the same light at a distance. Switch this off to restore the wide light. The Source renderer
and rim lights keep their own settings.
