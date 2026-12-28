# 0625. Keep first-person hands separate from world draws

28 December 2026 UTC · Accepted · RTX package

## Decision

The RTX entity lighting fix leaves hands and viewmodels to the game's own
rendering pass. A viewmodel drawn from RenderOverride can run the draw hooks
twice. [Facepunch documents this behavior](https://wiki.facepunch.com/gmod/ENTITY:RenderOverride).

For ordinary first-person world colour draws, suppress only the local body,
active world weapon and that weapon's separate world entity in the generic
draw hook. End the filter at the pass boundary. Exclude observer, remote
camera, third-person, sky, depth, reflection and render-target views.

The weapon shadow carrier supplies bones and never draws the original model.
Only its child draws the private copy. Both opt out of generic fixups. Recheck
the camera and weapon during the draw, discard stale private textures on a
model change within the same class and restore render state even on a failed
draw. This extends [0252](0252-the-weapon-copy-draws-only-with-its-private-textures.md) and [0393](0393-the-players-copies-are-the-players-at-any-distance.md).

The trigger in issue 60 was unspecified. These checks cover this package's
own draws. Other add-ons may also draw an independent copy.
