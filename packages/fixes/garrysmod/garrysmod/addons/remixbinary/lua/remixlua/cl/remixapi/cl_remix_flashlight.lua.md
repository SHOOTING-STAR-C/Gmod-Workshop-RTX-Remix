# cl_remix_flashlight.lua

Client component of the Remix flashlight. Loaded by the RTX fixes. It follows player and
network flashlight changes, positions the lights and supplies the flashlight settings panel.
The Source renderer keeps the player's engine light visible and pauses updates to the extra
Remix light. It restores a hidden engine light even on a frame that crosses the switch.
Side effects include light updates, network messages, local sounds and client settings.
No separate process or exit code.
