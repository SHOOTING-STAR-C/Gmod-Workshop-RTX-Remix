# 0537. The life of a character is made in the natives

- **Status** Revised 2026-12-28 from the decision of 2026-12-24, in the round "alive". Extended by
  [0566](0566-a-breath-one-can-see-and-a-body-that-is-no-doll.md) (a breath one can see, wetness by places, bodies
  that change hands).
- **Scope** The Model Hotloader's natives (`life.cpp`, `life_anatomy.cpp`, `life_face.cpp`, `life.hpp`), their
  interface [LIFE.md](../../packages/model-hotloader/source/LIFE.md). Package only. What a character feels, and when,
  is Lua's ([0531](0531-life-and-feelings-of-imported-characters.md)).

## Context

EEER, the user's own add-on for the game's models, moves faces and bodies from the server, some 16 times a second,
through flexes and bone manipulations. For an imported character that arrives coarse and dear: a lid shuts in 0.07 s
and gets one picture, names of controls are guessed, the same weight is a whisper on one face and a mask on the next,
eyes turned by one limit for all sink into the white or come through a lid, and each changed weight uploaded the whole
body.

## Decision

1. **Lua says what is true, the natives make motion.** Moods, looks, events and sounds go in when they change; breath,
   blinks, saccades, springs, tremor, weight and lips are made for every frame drawn, on the frame's workers, for
   whoever is seen.
2. **It lies over what is there** and writes into none of it: turns are put onto the pose the game gave before the
   skin, the hair and the clothing see it, weights are joined where expressions are expanded. Saves, copies and flexes
   never see them. What somebody else shows on a region of the face keeps that region; a hand that a tool has posed is
   left (Lua says so for a living body), and so are the physical fingers and the hands that an aiming animation poses
   round a gun.

3. Fit the available controls once when loading each model. Use the movement, side, eyelid
   closure and eye travel of the measured rig. Allow automatic selection, an explicit compatible
   mapping or Off for supported mouth slots. A disabled slot stays off. Earlier study lists
   of expression names are not global exclusions. See [0612](0612-expression-profiles.md) and [0617](0617-voiced-mouth-shapes.md).
4. Share eyelid travel among blinks, eye following and expression. Use one opening budget
   for shapes that move the same mouth. Couple a closing corrective to an available opening.
   A manual region takes priority. Independent tears, sweat and blush use the model fit ([0586](0586-live-face-snapshots.md)).
5. Blend emotions with the player's strength, style and timing settings. Apply combat
   composure independently of hostile behavior. A voice follows its playback clock while
   preserving a braced jaw when the selected expression requires one.
6. Retain the worker schedule, distance tiers, sleep and change thresholds. A slower update
   must preserve elapsed lip time, the final eye target and a current handoff. Update the
   visible pose when a real event or relevant setting changes. Release work at rest.

7. **A standing foot that the game lets tremble is held**, and what carries the character takes the feet along. A hand
   laid on a wound stays where it was laid, on the bone it lies on.
8. **An error ends the layer**, never the character.

## Consequences

- Life applies shared controls while it owns the face. Release other writers and retain their compatible inputs.
- New facts need Lua only, new motion the natives only. The four native files have to be built together.
- Tune the hit through the controls of the current writer. A particular player's mix is not a universal limit.
- A step takes 2 to 10 microseconds of a worker's time, a pose with it 2 to 3 more on the game's thread. In the game
  one to three characters took 0.026 to 0.036 ms a frame, all on workers. A standing character uploads what it did
  before.
- One who lies still at ease uploads in 15 % of the frames, some 26 MB a second (a reviewer's bench, from near); dead
  or posed nothing.
- A model without eye bones and without look expressions keeps its eyes still; one without expressions has only a
  body.
