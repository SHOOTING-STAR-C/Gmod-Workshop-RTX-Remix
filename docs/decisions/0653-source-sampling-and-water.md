# 0653. Reset MSAA for the requested profile and keep manual MSAA compatible with water

29 December 2026 UTC. PR #64. Supersedes the sampling condition in
[0643](0643-the-order-and-the-limits-of-a-switch.md) and extends
[0632](0632-source-simulation-draws.md).

## Context

With reconstruction and interpolation off in Source the player can choose MSAA. Selecting
FSR or a generator afterwards could leave the game waiting for a frame that required MSAA
to be off already. The same single-sample requirement also kept the simulated water pass
from running in plain Source with MSAA.

## Decision

The runtime reports bit 8 of `NativeLoaderRasterV1` for the effective single-sample request,
including Follow RTX. The other bits retain their meanings. The menu resets the sample count
and quality for RTX and for that request before any reconstructed frame is needed. It retains
the older successful-submission checks. The menu never enables MSAA or saves a video setting.

In plain Source with MSAA the scene uses the full viewport without temporal jitter. Visible
waves resolve the game's colour and a single depth sample into matching single-sample images.
The water pass uses those inputs and the native height field, then DXVK blits the result back
into the multisampled colour target. The original depth target remains available to later
draws. The still-water path avoids the resolve. See [patch 0251](../../runtime/patches/0251-Resolve-Source-water-at-manual-MSAA-and-report-the-s.patch).

This retains the player's explicit sample count when the temporal features are off. The
shoreline remains the map's. The 20-second guest delay and the
[Reflex queue setting](0639-two-frames-may-wait-while-reflex-is-on.md) are independent.
