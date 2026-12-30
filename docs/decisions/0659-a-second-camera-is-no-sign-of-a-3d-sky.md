# 0659. A second camera in a frame is no sign of a 3D sky

29 December 2026 UTC. GitHub issue 65.

## Context

With an add-on that shows the player's own body in first person, the map went off and on with RTX. With a second add-on that
moves the camera as a hand does, it did so far more often. A test compared every frame with its neighbours while the player
ran in a circle on Construct. The body alone broke 4 of 235 frames, both 22 of 212, and both with the view down 28 of 189.
Without the body there was none in 552. A broken frame was black, or showed the sky without the map.

The runtime finds the sky by its camera (`rtx.skyAutoDetect 2`). Source draws a map's 3D sky first, from a small room of its
own, and then the view. So when a frame had two cameras more than one unit apart, the first camera of the next frame passes
for the sky's, until a second one is seen. The RTX package has the 3D sky off, so the first camera is the view itself.
The body is drawn through a camera of its own, at the player's eye. As soon as the view had moved a unit away from the eye,
the body's camera was the second one, and the whole map passed for the sky in the next frame. 126 of 130 broken frames came
right after one with the body's camera more than a unit from the view.

## Decision

Source clears the depth buffer of the screen between its 3D sky and the view. Only a frame that goes on with another camera
than its first one right after such a clear had a 3D sky. A frame that did not tells the next one of a single camera, however
many it had (runtime patch 0253, `SourceSkyCamera`, `rtx.skyAutoDetectNeedsDepthClear`, on by default).

## Considered

- **A larger distance** (`rtx.skyAutoDetectUniqueCameraDistance`) hides a camera near the view and none that is further away.
- **Leaving out cameras like the one of this add-on**, whose far plane lies behind it (`cam.Start3D(..., 0.5, -1)`). This was
  the first attempt, as the ray tracer's view. It changed nothing, because the view was never the cause.
- **Counting the cameras before the clear** was the second. It repaired the flicker and broke a map's own 3D sky, where the view
  then looked out of the sky's small room: one draw through the view's camera comes before the clear.
- **The first camera draws again after the second one**, as the view does after the body. The sky's camera does so too: its
  blended surfaces come after that one draw.
- **Asking the game for `r_3dsky`.** The clear says it for each frame, also where the 3D sky is out of sight.

## Consequences

The same run in the game loses no frame now: none of 272 with both add-ons, none of 288 with the view down and none of 229 with
the body alone. With the rule switched off in between, 32 of 229 and 31 of 223 were lost. With the map's own 3D sky and both
add-ons it is none of 217, and the skyline stands where it did.

Add-ons may draw with any camera of their own, and clear the depth buffer for a weapon that is drawn over everything. One that
clears it and goes on with its own camera still looks like a 3D sky, as before. A map's own 3D sky (`nativeloader_sky_here
map`) is found as before.
