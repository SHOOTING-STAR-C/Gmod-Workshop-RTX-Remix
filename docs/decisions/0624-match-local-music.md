# 0624. Align a personal recording to the music bundled with a dance

28 December 2026 UTC · Accepted · RTX package

## Decision

When the player chooses music through either import path in [0449](0449-a-players-music-from-the-music-folder.md),
compare it locally with the original track when available. This starts enabled.
Use two muted, temporary game channels and their own playback clocks. Record
changes in six bands of log spectral energy on a 40 ms grid. Compare both
halves of the overlap and reject a weak result or a second similar peak.
Test progressively longer excerpts, up to 76 seconds of audio. The matching
work yields between frames. Only one pair of analysis channels runs at a time.

If a sound occurs later in the new file by a given amount, subtract that amount
from the dance's offset. Save the result within the existing personal offset
limits and let active playback use it. Saving a manual offset, replacing the
file or clearing the choice cancels the comparison. If the original is missing,
the track is too short or no match is clear, leave the ordinary import offset
available for manual adjustment. A change of tempo requires manual work.

No sound or analysis data is sent to the server. The existing settings request
names only the dance. No additional music is included in the package.

See the [music tests](../../tools/tests/motion_tab_harness.lua.md).
