# 0623. Keep the dance, gaze and camera on the same pose

28 December 2026 UTC · Accepted · RTX package

## Decision

A dancer can turn its face toward the initiating player's current view, independently
of eye tracking. Apply a limited, smoothed rotation relative to the sampled head
key in the frame of the eye attachment. Preserve authored motion and return only
an adjustment that this player still owns. The client poser and server use the
same calculation, including on pause. Leave face tracking off until selected.

Z offset override is separate from the ordinary correction in [0463](0463-dances-keep-the-feet-on-the-ground.md).
It places the lowest support of each pose on the floor, including jumps and stages.
Evaluate support again at the corrected level so a deep stage does not turn a
standing pose into a seated one. The two modes cache different jobs. Only a result
still requested by the active playback can reach the client. Large stage shifts
use a coarser encoding when needed. The manual height remains available.

Use the measured standing head height above the soles relative to 64 game units
for camera motion, including model scale. The reference stays fixed throughout
bows and jumps. Auto height starts on. Z override also applies the per-frame
correction to the camera in world units. A file built before this change needs
no rebuild. The server appends measurements after the old ground message.

A dancer killed while its NPC is still valid stops immediately. Remove the
temporary shadow colliders, leave the final pose for the death animation and
set the corpse to debris so the player can walk through it. A normal stop still
returns the original collision group and hull.

The [ground tests](../../tools/tests/mmd_ground_harness.lua.md) and
[server tests](../../tools/tests/motion_server_harness.lua.md) cover both writers,
changes during playback and both orders of the death events.
