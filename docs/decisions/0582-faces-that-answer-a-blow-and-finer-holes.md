# 0582. Facial responses to contact and bullet hole resolution

Revised 28 December 2026. The owner requested visible facial changes after a hit and selectable
bullet hole resolution. The previous categorical exclusion of particular facial shapes was
an implementation preference. Judge a response by the rig, contact, stage and player's choices.
Keep the separate graphics decision.

## Decision

1. **Respond on the parts the model can move.** Combine the initial impulse and a retained
   pose. Jaw, eyelids, cheeks, brows and eye direction can respond asymmetrically. Contact
   point, direction, strength, support and current posture determine travel and release.
   A harder impact can take over. A nearby surface can limit jaw movement while a brow,
   eyelid or lip still moves. See [0591](0591-impact-and-rest.md). A name or the emotion ascribed to a shape is
   insufficient reason to exclude it from every model.
2. **Distinguish voluntary expression from physical response.** Involuntary and passive
   stages use contact-driven motion. A brow or lip can move without waking the character.
   A change in facial shape does not itself create a new intention, voice or life stage.
   Conscious expression selection and mouth mapping use the measured model profile ([0612](0612-expression-profiles.md),
   [0617](0617-voiced-mouth-shapes.md)). Manual control keeps its region.
3. **Keep the controls effective.** `mmdhl_life_passive_face` controls contact-driven facial
   motion. The weak and strong mouth settings start at 50 and 95 percent. The final eye
   setting offers Off, Natural, Up, Freeze, Neutral, Random and Closed. Minimum opening,
   upward travel, settling time, displacement and hold are independent. Respect measured
   eye travel, available morphs and support. A rig need not implement every channel.
4. A blow can displace air and move the chest and mouth together ([0577](0577-what-strikes-the-dead-shows.md)). A muted or
   depleted sound leaves the mechanical impact available. The `out` state has its own
   breathing and involuntary movement. It can have a different endpoint from a dead body.
5. Use 512, 1,024 or 2,048 texels per side for a bullet hole mask. Keep the fallback to
   a smaller supported texture when resources or the renderer require it. The automatic
   preset selection and manual override are documented in [0583](0583-how-fine-bullet-holes-are-goes-by-the-graphics.md). The thumb correction
   in the same original build is recorded in [0585](0585-which-way-a-finger-bends-is-said-once.md).

## Measurements from the original build

The original four-impact offline comparison at 3840 × 2160 measured 22,000–31,000 changed
facial pixels at 60 cm and 9,900–20,000 at two metres. These were observations of specific
models and views. Use the [current results](../handover/alive-reevaluation.md#results-from-the-isolated-evaluation)
to assess the revised controls.

The original mask measurements were 1.3, 5.3 and 21 MB for a torn part at successive
resolutions. First-hole preparation took approximately 2.5, 5 and 8 ms before rendering.
The native memory limit was 160 MB per character.
