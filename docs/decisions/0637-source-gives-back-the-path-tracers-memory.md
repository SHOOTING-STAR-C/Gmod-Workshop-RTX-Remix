# 0637. Source gives back the path tracer's memory

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Runtime patches 0240, 0249 and 0250 ([runtime/README.md](../../runtime/README.md)).

While Source drew the game, the path tracer kept its images and buffers, DLSS Ray Reconstruction and the radiance cache,
and Source's own images and upscaler came on top: 4.8 to 5.0 GiB of video memory at 4K where RTX itself needs 4.4.

When Source takes over, the renderer now waits for the GPU, clears its bindings of path tracing resources (they would
hold them), releases the images that follow the resolution and Ray Reconstruction, and returns the memory to the driver.
The next traced frame makes them anew. The game stands still for its materials at both moments, and the history of all
of them was reset at a switch before, too. `rtx.gmod.releaseMemoryInSource` turns it off.

**The radiance cache stays,** for 60 MB and 76 bytes for each traced pixel, 0.2 GB in all at 4K with DLSS Performance.
At first it went with the rest and learnt the light anew on the way back, with everything already in the scene. In every
second try or more it got that wrong for a minute: a warm light flickered on the ground beside a character, up to half
as bright again as the lawn around it. The pull request, which reset the cache without giving it back, did the same. A
reset by hand while path tracing does it too, so it is how the cache starts and not what the switch leaves behind. The
light in the world is the same after a visit, so the first traced frame counts for the cache as a jump of the view
([0461](0461-the-radiance-cache-stays-over-a-camera-cut.md)). It starts anew when the map changed in between, which the
engine guard tells the runtime: the scene is cleared by any visit and is no sign of it. In 95 pictures after fourteen
returns the spot was not there again, and the bounced light is right in the first picture.

**So does the camera of the map's own sky.** The path tracer learns from one frame for the next which camera is that of
a 3D sky. Source's draws are not searched for it, so on a map that shows its own sky the first traced frame took the
sky's camera for the view. It showed the sky's small model, and the view's two jumps cleared the scene and the cache at
every return. The last traced frame's knowledge holds now until the next one.

On gm_csgoagency at 4K (GiB of video memory, one launch of the pull request and two of this branch):

| | Pull request | Now |
|---|---:|---:|
| Source | 5.28 | 3.35 and 3.38 |
| RTX after the visit | 5.04 | 4.38 and 4.42 |
