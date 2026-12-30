# 0670. Visible shadows from the two RTX flashlights

Proposed 30 December 2026 UTC. Applies to the player flashlight and the MMD key light.

## Observation

In the [Construct comparison](../RESEARCH.md#rtx-flashlight-shadows) the lamp sits on the viewing axis.
The model hides most of its own shadow. The large emitting sphere softens what remains. Moving the lamp
sideways alone leaves a diffuse patch. Reducing its radius alone still hides the silhouette.

## Decision

Offer **Cast RTX shadows**, enabled by default. Move a centred source 18 units to camera right and
8 up, reducing this shift linearly for beams narrower than 25 degrees half-angle. A hull trace from
the camera limits travel at brush surfaces. Aim at the hit point of a trace from the camera along the view
or at the same body point when the MMD light tracks a dancer. Use the view direction over open sky.
An explicit side or height offset keeps its own position and direction.

A positive forward offset may carry the lamp past a nearby prop. The shoulder and the line of
sight can pass on opposite sides of it. Allow the focused radius plus one unit, at least four
units, for both the hull and the surface under the crosshair. Limit travel along the view and
toward the lit face. When the eye is already closer, prevent movement further into the face.
A tracked body point has no surface plane. If the hull trace returns nothing at map start, keep the source
at the eye for that frame. Discard missing sight and brightness samples. The debug display draws
the submitted beam and keeps the original metering point.

A fixed convergence distance put the centre of the beam 34 units left of the crosshair at 500 units
with a forward offset of -20. A sight trace corrects this for nearby and distant targets. The separate
horizontal and vertical sliders turn the resulting beam by up to 45 degrees in either direction.
These offsets use axes perpendicular to the beam, follow camera roll and apply in either mode.
Turning off Cast RTX shadows selects the original broad source, as requested. Remix still traces
light paths in that mode. No global shadow option changes.

For a sphere of radius R and peak channel L, increase radiance by the smallest of 25, R squared and
60000 divided by max(1, L), with a floor of one. Divide radius by the square root of that factor.
The product of radiance and emitting area stays constant. Very bright beams keep a larger source
to limit the extra radiance. The original radius and position still feed the distance meter so the
sampling pattern, automatic gain and character selection stay stable.

## Consequences

A centred flashlight uses a short hull trace and, unless tracking a dancer, a sight trace per update. Highlights and illumination very close to
the camera can change. The two checkboxes restore the original look independently. No saved offset,
brightness, exposure, beam width or global renderer setting is rewritten. Source projected textures,
the MMD rim light and the engine flashlight do not use this adjustment.
