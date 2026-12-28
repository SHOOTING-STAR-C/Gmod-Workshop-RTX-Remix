# 0629. Map renderer and separate profiles

28 December 2026 UTC. PR #64 review and issue #66. Field branch only.
Extends [0597](0597-in-game-renderer-switch.md) and [0628](0628-source-switch-recovery.md).

The menu realm owns two independent hide flags. Each lasts for one process.
The home page can select the next map renderer through a boolean menu binding.
It cannot initiate an in-game material reload. The renderer itself keeps the
preference across client Lua states. Starting the process always selects RTX.
The client requests the selected path before play, then waits for map timers
and the frame boundary to change material families safely.

The companion saves three Source settings. The runtime accepts only the enumerated
upscaler, quality and generator in one word. By default Source follows a live
DLSS or FSR selection and the current RTX frame generator. It uses full input
resolution even when the path tracer works at a lower resolution. With a different
RTX upscaler, following it uses the original Source image. Unsupported features
fall back to real frames. The status line reports successful submissions.

The command stream selects the effective generator while the Source path owns
the scene. Presenter selection and interpolation use that choice. Exiting Source
releases the override. The original RTX options remain authoritative. The RTX
quality menu also sets the exact option `rtx.fsr.preset` through the [fixes
policy](../../packages/fixes/licenses/oversized-skinning/fsr-quality/README.md).
Only a single digit from 0 to 4 is accepted. This adds one package-owned setting
under [0234](0234-what-a-server-a-workshop-item-and-lua-may-reach.md) and keeps
the native package trust rules unchanged.

MSAA is a separate device setting. The temporal path needs single-sample colour
and depth. The controller can request zero samples and quality and waits for
that change before applying incompatible settings. It never saves a nonzero
value for restoration. A direct player selection can stand only in Source
with both reconstruction and frame generation off.
