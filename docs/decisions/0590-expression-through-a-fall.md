# 0590. One expression through a fall

Revised 28 December 2026 from the Alive 6 evaluation of 25 December 2026. Package only.

## Why

A hit could arrive while the NPC was being replaced. The new body had no impact to play, the server sent
zero effort once the fall started, and the client shortened every breath as soon as the character began
to fade. A long interval of awareness could look like a resting face.

## Decision

The [mind](../../packages/model-hotloader/mmd_hotloader/lua/mmdhl/life_model.lua.md) carries the slower
response across a change of body. Its sources are the injury, the effort of moving, the person in view
and the time remaining in the stage. A new carrier can start in the middle of a reaction. Reading the
state consumes no random numbers and changes no deadlines. Lying down alone cannot create an injury.

The two packed integers retain their layout. The client starts its first breath after reading the
incoming moods. Fast intakes and occasional catches give way to smaller, less frequent breaths. A
glance at a visitor eases the squint. An effort to move tightens it. A free, conscious character
resting face down can turn once toward the nearer cheek using the existing neck and torso joints.


Use authored pain shapes when their actual vertices fit the model's mouth. The automatic
fitter checks the lip region and travel. Compatible vowels, lids and brows can carry an
expression on a rig with fewer shapes. Honor model mappings and deliberately disabled
channels. A closing correction can borrow the model's own opening within one combined
range. If the reference is unavailable, identify that dependency in the editor. Keep
a voiced clench visibly distinct from an open shout where the rig permits it. Manual
regions retain control ([0586](0586-live-face-snapshots.md), [0612](0612-expression-profiles.md), [0617](0617-voiced-mouth-shapes.md)).

Use the host's refresh window and maximum extension for repeated hits. They start at
600 and 1,500 milliseconds. Zero refresh allows a fresh choice for each hit. A new
injury can deepen a current expression without stacking incompatible mouth shapes.

The [voice](../../packages/model-hotloader/mmd_hotloader/lua/mmdhl/life_voice.lua.md) asks for the
duration of each active stroke independently of the pause that follows. Older clients keep the original
four return values. The same speaker continues across a handoff. A change of state ends any incompatible
voice and lip track, even at zero volume. The last exhale and air displaced by contact remain separate.

## Consequences

The existing breath, voice, facial and motion controls remain separate. Idle breathing keeps its previous
scale. The current nonverbal roster is described in [0613](0613-nonverbal-reactions.md). A test that observes a playback request cannot assess the mix
at a player's actual listening volume.
