# 0535. Active Ragdoll shares expression controls with Life

Revised 28 December 2026. Dynamic Active Ragdoll starts enabled under [0578](0578-the-dynamic-active-ragdoll-is-on-by-default.md).
This decision updates the division of work in [0330](0330-active-ragdolls-bent-elbows-a-level-head-a-look-and-a-face-of-its-own.md).

## Decision

1. Choose the face writer by ownership. When Life owns an imported character, the Active
   Ragdoll face controller releases its writes. **Keep the applicable controls active on
   the writer the player sees.** Forward overall, pain, fear, effort, strain and declining
   expression strengths, hit style, timing, eyes, gaze and compatible EEER mouth choices.
   A local module can support motion, expressions and mapping to different degrees.
   Identify unavailable choices in the interface ([0612](0612-expression-profiles.md), [0618](0618-native-life-capabilities.md)).
2. Dynamic, Wince, Grit teeth, Gasp and Shout are expressible preferences. Respect the
   model's measured range and the regions held by tools. Carry the chosen reaction
   through a handoff. Resume live control after release. A limited rig may substitute
   a compatible movement ([0617](0617-voiced-mouth-shapes.md)).
3. Report lift, drop, release, land, effort, rise, startle, sigh and death events, sustained
   changes in strain, tiredness, cold and fear, hand ownership and neck targets through
   the existing adapter. Keep `MMDHLActiveFeeling(body, npc or NULL, what, strength)`
   available to other add-ons. Isolate errors in their listeners.

## Consequences

A setting should produce an observable change on a suitable rig even with the legacy
writer released. Check both ownership modes and handoffs. The player's independent
camera and steering stay with EEER ([0610](0610-life-ownership.md)).
