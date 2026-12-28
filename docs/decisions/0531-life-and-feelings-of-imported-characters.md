# 0531. Life and feelings of imported characters

Revised 28 December 2026. The owner requested expressive, responsive characters and control over
their reactions. The earlier seven-second limit and the preference for subdued reactions were
implementation choices. They do not define the requested behavior.

## Scope

Life coordinates imported characters across the Model Hotloader, Dynamic Active Ragdoll and
standalone EEER. It uses the native animation system in [0537](0537-the-life-of-a-character-is-made-in-the-natives.md), the voice path in [0539](0539-imported-characters-are-heard.md) and
the joint solver in [0532](0532-muscles-for-ragdolls-inside-the-dynamic-joints.md).

## Decision

1. The server tracks the character and sends changes in state and events. Clients animate the
   visible character. Keep the shared messages and avoid sending per-frame facial weights.
2. Pain, exertion, mood, trust and attention evolve with events and time. A short look toward a
   hand can precede a return glance. Mark the reply complete once its target goes out. Respect
   deliberate aim and a partner leaving. The idle and crowd schedules limit background work.
   Give a direct interaction priority over incidental reactions ([0619](0619-life-crowd-priority.md), [0620](0620-returned-gaze.md)).
3. Use `mmdhl.life.Owns(ent)` to select one writer. Apply the relevant Active Ragdoll controls
   and compatible EEER mappings through that writer. Let manual poses, animation and weapon
   grips keep the regions they control. Standalone EEER handles ordinary characters, the
   player's death camera and steering ([0535](0535-active-ragdolls-tell-the-life-layer-what-happens.md), [0610](0610-life-ownership.md), [0612](0612-expression-profiles.md)).
4. Carry the same state across the NPC, its active body and its corpse. A respawn begins a
   new life. Preserve explicit model, seed, voice, temper and saved state through the supported
   copy and restore paths. A body coming back into view keeps its age ([0616](0616-repeat-ragdoll-identity.md)).
5. Life starts enabled. Honor the main switch and the choices for each kind of character.
   Stop idle processing when there is no eligible character. Keep the host's authority over
   shared settings and the listener's authority over local playback.
6. **Let the stage settings and the injury determine duration.** Conscious movement, involuntary
   movement and passive responses have separate rules. The two timed stages default to 45 and
   35 seconds before variation. The host can set them independently or skip either. A quiet
   sequence is an adjustable variation. The player can change its chance and strength. Pressure,
   contact and later hits can still produce local responses after voluntary movement ends.
   See [0564](0564-the-last-moments-and-what-is-left-of-a-body.md), [0576](0576-four-stages-from-life-to-death.md), [0577](0577-what-strikes-the-dead-shows.md) and [0611](0611-movement-and-damage.md). Water rescue has its own conditions ([0565](0565-ragdolls-can-drown.md)).

## Consequences

A character can react while keeping an authored pose on a different body region. An unavailable
morph can use another compatible channel. The expression editor and Face Poser have different
jobs. The first selects model mappings and the second holds a pose ([0586](0586-live-face-snapshots.md)).

Keep the original game dialogue by default. Give recognized injury sounds their own replacement
policy. The custom recordings are nonverbal by the owner's current choice ([0613](0613-nonverbal-reactions.md)).

Preserve deliberate Life settings when compatible preferences are imported. A saved silent voice
stays silent. A missing preference can use an applicable earlier setting. Do not treat a previous
migration or an individual player's stage length as the default for everyone ([0614](0614-life-choices.md)).
