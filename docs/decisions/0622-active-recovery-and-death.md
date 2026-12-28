# 0622. Keep the active body through death and finish a supported get-up

28 December 2026 UTC · Accepted · RTX package

## What changed

An imported NPC follows its physical body so targeting still works while it is down.
Moving that hidden NPC can fire a stock step event. Its driven feet can also make
contact while it lies on the ground. At death, announcing the same ragdoll through
the usual corpse hook used to replace the binding the client had just been using.

## Decision

- Filter step events only on a taken NPC, in both realms. Verify the living body's
  current balance and posture before reporting a step. Quiet contact, sliding,
  impact and normal walking are separate decisions.
- Keep the standard death event. When the same body already names this actor,
  generation and asset, notify the character registry without rebinding the rig.
  The client keeps its simulation and painted hits. Fresh corpses and later
  viewers still use the ordinary inheritance and damage history paths.
- When a get-up finishes, verify the physical head and hips, ground contact,
  velocity, current restraints and the NPC hull at the foot-aligned destination.
  A clear landing blends from the actual pose into the NPC animation. A fresh
  hit can interrupt the blend. A new balance attempt, when needed, counts only
  time remaining from the hit.
- A joint at its limit can lag the clip while the trunk stays on course. Check
  the actual poses when the native maximum exceeds the threshold. Give a partly
  raised torso up to a second after measurable upward progress with clear
  headroom. Holds, real obstructions and injuries still take precedence.

This extends [0562](0562-what-one-sees-of-a-character-never-jumps.md) and [0450](0450-bullet-holes-for-later-players-corpses-and-copies.md).
The [active tests](../../tools/tests/test_hotloader_active.py.md) include
occupied, unsupported, restrained and interrupted landings.
