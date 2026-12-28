# 0586. Face Poser reads the expression rendered by the client

Revised 28 December 2026 from the Alive 5 evaluation of 25 December 2026. Package only.

## Why

The host sees the stored Source flexes and extra morphs. The client adds the character's expression when rendering.
Copying only the stored flexes left the sliders at zero in the middle of a blink or a reaction. Copying expanded
PMX groups would apply a group and its children twice.

## Decision

The client module exposes `LifePose` in version 5. For the current character it returns the final input weight of
each facial morph by index before groups expand. The existing getter still returns the underlying weights.
A click samples the client view once, with the flex scale accounted for. Named copy and presets use the same
sample. Ordinary models keep the installed tool's handlers.

Sandbox runs right-click only on the server in single player. The host asks the selecting client for one reply.
The reply must match the pending ticket, current tool, entity, generation and rig and pass the edit check.
The handler checks the complete length, at most 64 indices and all values before it writes. Old replies expire.
The client sets the native sliders and the extra controls after confirmation. The tool can then keep replaying
the sliders without overwriting that frame. Its Resume live expressions button releases the selection and
restores the previous facial controls. Fingers and breath have independent owners.


Combine automatic vowel and corner movement within the model's measured opening. Leave
manual weights outside that budget. For tears, sweat and blush, travel beyond two iris
heights triggers a fit check. An overlay can move a long distance from storage behind
the face. The fitter checks the final vertices against the mouth and both eyes, checks
depth and excludes collisions with eyelid vertices. A suitable independent vertex overlay
can participate. Keep a separate preference for each effect on each model. An unsuitable
automatic overlay remains available to the manual tools ([0612](0612-expression-profiles.md)).

A capture transfers only the intended regions. Preserve a later manual edit when a delayed
batch, handoff or cleanup arrives. Resume returns the current live state, including the
active mouth and gaze preferences ([0610](0610-life-ownership.md), [0617](0617-voiced-mouth-shapes.md)).

## Consequences

When the old scale cannot represent a live weight, the tool uses unit scale for the face. Unrelated controls
retain the earlier scale. A new body inherits the previous face, avoiding a frozen expression through a handoff.
The original scale returns on Resume. A prediction replay does not repeat the original slider commands.

Bone-only eye movement has no corresponding slider. The snapshot records morphs. A client with an earlier
native module retains the old controls. There is no per-frame capture or continuous network stream.
See [the native calls](../../packages/model-hotloader/source/LIFE.md) and
[the tool](../../packages/model-hotloader/mmd_hotloader/lua/mmdhl/faceposer.lua.md).
