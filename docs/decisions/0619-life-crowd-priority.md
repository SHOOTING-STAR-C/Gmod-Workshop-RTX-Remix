# 0619. Give the selected character priority in a crowd

28 December 2026 UTC · Local evaluation · Life controller

## Observation

Repeated hits could choose the same five witnesses because the server walked
its entity table in the same order on every hit. A frozen actor or someone
already in too much pain could spend a slot. A second impact far outside the
watcher's range could take the motor from the character being watched.
The listener's fixed 900-unit bonus could also let a close bystander take
the target's channel when the target's own cue would have been audible.

## Decision

Keep the five-witness limit and the existing cooldowns. Check state, pain,
pose, distance and perception. Fill two places by proximity and rotate the
remaining three by least recent response. Distance and entity index break
ties. A blocked witness never consumes a place. Strong nearby events keep
their existing audible path. Use the same eligibility check when creating
the actual response. Only the damage callback does this work.

A direct impact still has precedence over an automatic pulse. For simultaneous
impacts, keep the current target, then favor the watched area and visible
contacts. The freshest of two equivalent contacts can still take a slot.
Consult the viewers' aim only for contention. If no motor is free, do not
defer a short impulse for a later frame. Physical momentum remains untouched.

At the listener's voice cap, first compare the listener's character and
the actor under the crosshair with other sources. Use the bank's existing
distance and level estimate to decide whether to prioritize a distant target.
If an older sound library cannot estimate the loss, retain the target priority.
Within a group, keep the existing urgency and distance rule. Opening a channel
does not change a clip's gain. No priority decision changes breathing.
Only preempt another source after successful playback.

## Checks

Exercise 20 witnesses with repeated, rapid, obscured and distant hits.
Compete for one, four and six motor slots. Confirm the target can change.
Measure actual voice starts, separate from lip motion, at and beyond the
range estimate. Check a live reduction in the channel limit. Compare game
timings with diagnostics disabled on both sides. In the diagnostic mode
the crowd records distinguish an unavailable actor, a protected target,
a cooldown and a full budget.
