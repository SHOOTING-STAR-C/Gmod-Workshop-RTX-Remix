# 0564. Movement through a fall, decline and rest

Revised 28 December 2026. The owner asked for the missing responses during and after a
fall. The original document treated several omitted EEER movements and fixed timing choices
as design requirements. Those choices do not constrain the recovered controls.

## Decision

1. Create a plan using the hit, its direction, body region, speed, support, current pose and
   character state. Carry that plan across a change of body. A comparison seed applies to
   new sequences. Preserve a character's stored seed.
2. Use internal joint targets and balanced torques within the physics step ([0306](0306-ragdoll-joints-inside-the-physics-step.md), [0532](0532-muscles-for-ragdolls-inside-the-dynamic-joints.md)).
   Begin from the actual limb angles. Respect shoulder travel, contacts, frozen joints,
   holds and manual poses. A new direct impact can interrupt a slow release.
3. Schedule voluntary actions, gaze, smaller gestures, breathing and local reflexes
   independently. Wound protection, injury grips, organic motion, brief stiffness, running
   on, an upright stumble, head reactions and involuntary contractions each have controls.
   Upright stumbling, spontaneous contractions and ordinary fall tension start enabled.
4. Let the active controller handle its own portion of the fall. Continue at handoff from
   the current state. Preserve continuous expression, hand ownership and age ([0590](0590-expression-through-a-fall.md), [0591](0591-impact-and-rest.md)).
   Use [0576](0576-four-stages-from-life-to-death.md) for the four stages and their separate duration settings.
5. As spontaneous movement settles, real contact can still cause a local reaction. A pickup
   or a gentle release should not be counted as an impact. Let a body sleep when its work
   ends. Use [0577](0577-what-strikes-the-dead-shows.md) for the displaced air and [0582](0582-faces-that-answer-a-blow-and-finer-holes.md) for the face.
6. Keep mortality and the optional loss of voluntary responses separate. A library
   ragdoll's weighted mortality threshold defaults to 100. Zero disables that route to
   death. The independent passive threshold starts at zero, with a default contribution
   cap of 10 per event. Preserve the crossing hit, remaining deadline and saved stage.
   Bringing a character back clears obsolete actions and accumulated passive state ([0611](0611-movement-and-damage.md)).
7. Keep the existing update schedule. The six, four and four movement allowances are
   configurable defaults. Direct interaction and visibility matter in a crowd. A frozen
   character can leave a slot free. Expired impulses must stay expired on return ([0619](0619-life-crowd-priority.md)).

## Verification

Exercise different limb contacts, interruption, an ordinary fall, a shortened sequence,
a long rest and an explicit revival. Compare both enabled and disabled options, including
the case where the active controller hands the body to the ordinary solver. See the
[motion tests](../../tools/tests/test_hotloader_motion_recovery.py.md).
