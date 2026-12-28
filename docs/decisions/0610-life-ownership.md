# 0610. One expression writer through a change of body

27 December 2026 UTC · Local evaluation · Package only

## Problem

The Life layer, Dynamic Active Ragdoll and Enhanced Entity Animation and Expression Response (EEER)
could all have an opinion about a face. Two cached decisions disagreed with a group switch for up
to 50 and 200 milliseconds. Turning on the first eligible group mid-map could create a character
without starting the controller. Switching the last one off could leave a timer and damage callbacks.
The original legacy adapter could accumulate another guard at each toggle.

## Decision

Keep the [ownership contract](0531-life-and-feelings-of-imported-characters.md). Life invalidates the
cached owner on a handoff. Active immediately releases the previous face and eyes and checks the
same revision before another hit. Between changes the old polling limits stand. A roster change
reconciles the timer with the characters that Life actually serves. The hidden and visible halves
of one handoff have a tick to exchange their state before pending work is retired.

When EEER already checks ownership itself, its own checks remain in charge. For older copies the
call order is the original function, Active's guard, then Life's guard on the outside. A refresh
temporarily lifts only exposed adapters, then restores them before handling an actor. An unrelated
add-on's replacement stays in place. The old velocity clamp must check the owner of the new body as
well as the actor. Camera, input, ordinary NPCs and unowned ragdolls remain available to EEER.

A [Face Poser capture](0586-live-face-snapshots.md) or Resume publishes the actual resulting pose
immediately. The native writer releases its own held regions. It respects the player's earlier pose
when that was the starting state. A dance retains its animation. A change of model or an expired
selection never transfers a snapshot to a different rig.

## Observation

`mmdhl_life_trace` and `mmdhl_life_trace_sv` expose the current writer, body, settings, stage,
holds and decision history. They have no listener while inactive. The console starts local capture
and may explicitly write a report. A guest cannot enable server capture. See the
[trace commands](../../packages/model-hotloader/mmd_hotloader/lua/mmdhl/life_trace.lua.md).
The [life tests](../../tools/tests/test_hotloader_life.py.md) exercise same-tick transitions, loops
of twenty switches, save and release, and the bounded diagnostic history.

## Returning to view

A hidden person can come back on the same entity. Retiring a binding must invalidate
the host's record of what was sent. Otherwise all four fields can remain clear on
the client while the server believes the earlier identity is still present. Check
the asset again, refresh a preference edited while hidden and republish the identity,
pose and gaze. An actual change of character needs a new mind.

A client-created ragdoll has no server clock. Both the corpse switch and a temporary
viewer opt-out release the writer. Keep the starting time and any existing stage
deadlines under a weak entity key. On return discard expired cues and account for
the original time of death. Never queue work for an unknown numerical index. A
contact already tied to a valid imported carrier may wait one second for the first
complete binding. Recheck identity before each delivery and discard expired, hidden
or mismatched entries. Admission is bounded to 48 before registration and 24 per
actor. The normal client watcher delivers pending contacts without a new timer.
