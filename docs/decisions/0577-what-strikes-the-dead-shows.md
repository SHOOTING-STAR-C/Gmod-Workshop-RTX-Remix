# 0577. Passive motion and air displaced by contact

Revised 28 December 2026. The owner requested a visible response to later hits and the sound
of displaced air. Subtle defaults leave the amount under player control.

## Decision

1. Apply `mmdhl_life_reactions` over its full 0–200 percent range, including the difference
   between 160 and 200. Start with the contacted region, direction, support and strength.
   Joint travel, torque and available motion constrain the result. Holding or freezing
   the body must not accumulate a delayed response ([0611](0611-movement-and-damage.md), [0591](0591-impact-and-rest.md)).
2. Account for the air available at the moment of contact. In `life_model.lua` a hit
   to the chest or belly uses 35–70 percent of the reserve. A head hit uses one tenth.
   A limb alone uses none. Pressure and landing have separate shares. Recovery is
   exponential with a three-second time constant. After death, capacity changes smoothly
   from 0.8 to 0.4 between 160 and 200 seconds. Preserve the fraction already spent.
   Recompute on contact so a resting body needs no new timer.
3. Treat displaced air as a physical sound with its own level. Select a puff, pressed
   breath or sigh for the contact. A conscious vocal response, a breath cycle and a
   final exhale have their own triggers and controls ([0539](0539-imported-characters-are-heard.md), [0569](0569-breath-is-heard-close-by-only.md)).
4. Move the face and body immediately. Group rapid hits into one pending air sound,
   normally 0.25 seconds after the last hit or 0.30 for a hard one, with a 0.60 second
   limit. A stronger qualifying hit can revise the sound. Keep air spent by intervening
   pressure or landing spent. Preserve distinct events across the deadline.
5. Use the game trace on the struck body, then the nearest limb segment when needed.
   Keep `MMDHLLifeBlow(ent, stage, kind, part, s, dir, air, left)` available to observers.
   The face and eye controls in [0582](0582-faces-that-answer-a-blow-and-finer-holes.md) remain independent.

## Evidence

Original offline localization covered 3,334 surface hits. The original in-game trace
identified 7 of 7 and 17 of 17 aimed contacts in two samples. The revised
[motion cases](../../tools/tests/test_hotloader_motion_recovery.py.md) cover the
response range and interrupted actions. The [voice checks](../../tools/tests/test_voice_recovery.py.md)
cover dispatch and playback. Distinguish a queued cue from a sound the listener heard.
