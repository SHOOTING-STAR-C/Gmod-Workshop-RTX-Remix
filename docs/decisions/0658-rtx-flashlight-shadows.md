# 0658. Visible shadows from the two RTX flashlights

Proposed 30 December 2026 UTC. Applies to the player flashlight and the MMD key light.

## Observation

In the [Construct comparison](../RESEARCH.md#rtx-flashlight-shadows) the lamp sits on the viewing axis.
The model hides most of its own shadow. The large emitting sphere softens what remains. Moving the lamp
sideways alone leaves a diffuse patch. Reducing its radius alone still hides the silhouette.

## Decision

Offer **Sharper RTX shadows**, enabled by default. Move a centred source 18 units to camera right and
8 up, reducing this shift linearly for beams narrower than 25 degrees half-angle. A hull trace from
the camera limits travel at brush surfaces. Aim back at the old beam axis 180 units from the original
source, or at the same body point when the MMD light tracks a dancer. An explicit side or height
offset keeps its own position and aim.

For a sphere of radius R and peak channel L, increase radiance by the smallest of 25, R squared and
60000 divided by max(1, L), with a floor of one. Divide radius by the square root of that factor.
The product of radiance and emitting area stays constant. Very bright beams keep a larger source
to limit the extra radiance. The original radius and position still feed the distance meter so the
sampling pattern, automatic gain and character selection stay stable.

## Consequences

A centred flashlight costs one short hull trace per update. Highlights and illumination very close to
the camera can change. The two checkboxes restore the original look independently. No saved offset,
brightness, exposure, beam width or global renderer setting is rewritten. Source projected textures,
the MMD rim light and the engine flashlight do not use this adjustment.
