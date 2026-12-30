# cl_remix_flashlight.lua

Client component of the Remix flashlight. Loaded by the RTX fixes. It follows player and
network flashlight changes, positions the lights and supplies the flashlight settings panel.
The Source renderer keeps the player's engine light visible and pauses updates to the extra
Remix light. It restores a hidden engine light even on a frame that crosses the switch.
Side effects include light updates, network messages, local sounds and client settings.
No separate process or exit code.

**Cast RTX shadows** (`rtx_flashlight_shadow_focus`, on by default) moves a centred beam 18 units right
and 8 up at a half-angle of 25 degrees or wider. A short hull trace limits the displacement at walls.
A nonzero right or up offset places the light manually. The beam uses a smaller source with higher
radiance for the same light at a distance. Switch this off to restore the wide light. The Source renderer
and rim lights keep their own settings.

The RTX angle settings `rtx_flashlight_angle_yaw` and `rtx_flashlight_angle_pitch` range from -45 to 45 degrees.
Positive angles turn right and up relative to the camera. At zero the shifted light aims at the visible surface
under the crosshair. Over open sky the beam is parallel to the view. Manual positions keep their own axis.
Turning off Cast RTX shadows restores the broad source. The angle controls still work in that mode.

A close prop can lie in the crosshair even when the shoulder passes beside it. The automatic
position leaves room for the focused sphere at the visible face, even with a forward offset.
The wall check uses the focused radius plus one unit, with a minimum of four. While
the game cannot check clearance, the light stays at the eye. A missing sight trace clears
the previous target and missing brightness samples are ignored.

With `rtx_flashlight_debug 1`, the yellow beam and marker follow the submitted RTX light.
The cyan point still shows the distance measured along the original axis.
