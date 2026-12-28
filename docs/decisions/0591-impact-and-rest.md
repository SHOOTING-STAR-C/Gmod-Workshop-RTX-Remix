# 0591. Hold the first recoil and let the last movements finish

Revised 28 December 2026 from the Alive 6 evaluation of 25 December 2026. Extends [0588](0588-faint-and-settle.md).

## Why

In close-up, the jaw sprang closed in the gap between a short kick and a slower second movement. The
unconscious period and the time after the last breath each began with a fresh set of relatively strong
movements. A physics gun could interrupt one of the gestures between two queued beats.

## Decision

A real hit has an immediate impulse and a retained pose that begins during that impulse. Contact location,
strength and direction set its size, the leading lid and the length of the hold. Pressure and landings
use shorter timing. One volley shares a pose. A stronger strike can take over from a soft contact. The
floor limits the travel of the jaw while still allowing one lid, the brow and the lip to move.

The [last movement](../../packages/model-hotloader/mmd_hotloader/lua/mmdhl/life_last.lua.md) starts
from the current joint angles. A wrist, heel or elbow relaxes and can catch once as the gaze drifts.
A shortened stage still ends on time. An unconscious character can have a small sequence from forearm
to hand or calf to foot. Side choice accounts for the injury, an uppermost limb and joints trapped
against the floor. Each sequence has a deadline. Time already spent unconscious affects the remaining sequence.
The host can tune the chance and strength of quieter movement ([0576](0576-four-stages-from-life-to-death.md)). At the default setting the final movements after an ordinary death span about a minute,
sometimes longer. A sudden head injury uses a shorter interval.

A held or frozen character skips the intervening movements. A new hit takes priority. A temporary faint
can be interrupted by help. Bringing a character back releases old muscle targets and stops the last
exhale. Full rest stops the work. No new per-frame Lua listener or permanent physics controller is needed.

## Consequences

The end of automatic movement can delay timed cleanup. The moving, passive and automatic nerve
budgets are adjustable. Preserve stage timing and tool ownership when a slot changes.
A new impact uses the current pose and the full selected response range ([0611](0611-movement-and-damage.md)). A hand under a body cannot always move. The direction of a
fall can leave the face partly hidden by the ground, an arm, clothing or hair.
