# 0576. Four stages from life to death

Revised 28 December 2026. The owner asked for a longer interval before the passive state and
four distinguishable stages. The pace of individual gestures was an implementation choice.
The previous fixed description of restrained movement did not come from the owner.

## Decision

1. A single state machine controls the character through the fall. The server owns networked
   characters. A client handles a corpse that exists only in its game.

   | Stage | State | Behavior |
   |---|---|---|
   | 1 | Living | A character can be awake, asleep or temporarily faint. A recoverable faint has its own clock. |
   | 2 | Down and conscious | A character can look toward someone, guard an injury, reach, turn, brace, crawl, breathe and vocalize. |
   | 3 | Involuntary | Breathing, settling, local reflexes and responses to contact can continue. A fatal plan can end with a last exhale. |
   | 4 | Passive | A resting body can respond to a new contact through its joints, face, eyes and available air ([0577](0577-what-strikes-the-dead-shows.md), [0582](0582-faces-that-answer-a-blow-and-finer-holes.md)). |

2. Query `Life.Stage(ent)` and observe `MMDHLLifeStage(ent, stage, before)` on either side.
   Preserve the state through a change of body. Drowning and rescue retain their own timing.
   An optional accumulated damage threshold can stop voluntary actions without scheduling
   death. A later mortal event can start a fatal plan separately ([0611](0611-movement-and-damage.md)).
3. **Choose movement from the character's condition and surroundings.** Look, gesture,
   small movement, breathing, voice and contact have separate clocks. The plan considers
   injury, remaining strength, available limbs, support, posture and nearby people. The
   current pace factor begins at one and increases after 14 seconds to at most two. It
   scales selected intervals. There is no prescribed number of gestures per second or
   guaranteed gesture every six seconds. A new impact can interrupt a settling movement.
   `mmdhl_life_quiet_chance` defaults to 20 percent and `mmdhl_life_quiet_strength` to
   75 percent. Both are adjustable from 0 to 100. A quieter sequence can still include a
   shoulder lift or a crawl. The player can disable the variation or remove the reduction.
4. A configured head reaction, a nearby blast or loss of consciousness can take the character
   directly into stage 3. Sudden incapacitation uses a shorter interval. Setting stage 2 to
   zero alone preserves the normal stage 3 calculation.
5. Distinguish the initiating hit from additional damage. A follow-up can shorten or end a
   fatal plan. A contact with the ground during the fall has its own physical response.
6. Preserve the existing protection against automatic cleanup during a fatal sequence.
   Respect deliberate cleanup, revival, poses and tool control. Discard expired movement
   instead of storing a burst to play on release.
7. The initial limits are six bodies under muscle control, four passive within that group
   and four automatic nerve responses within the passive group. Each setting accepts 1–20.
   Preserve the nested limits and favor current interaction when a limit falls. Stage time
   continues outside the movement budget ([0619](0619-life-crowd-priority.md)).
8. `mmdhl_life_dying` sets the conscious duration from 0 to 180 seconds, initially 45.
   `mmdhl_life_out` sets the following duration from 0 to 120 seconds, initially 35.
   Zero skips the corresponding timed stage. These are nominal lengths. Damage, character
   variation, the fall and a handoff affect observed durations. Preserve existing choices.

## Verification

Use the [motion cases](../../tools/tests/test_hotloader_motion_recovery.py.md) for zero,
independent and long settings. The [game checks](../handover/alive-reevaluation.md#results-from-the-isolated-evaluation)
include a short sequence and contact after settling. A short recording does not measure
the longest selectable sequence.
