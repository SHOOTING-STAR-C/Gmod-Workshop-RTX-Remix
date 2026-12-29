# 0636. The Standard sky's clouds are marched where the sky is seen

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Runtime patch ([runtime/README.md](../../runtime/README.md)).
- **Goes with** [0249](0249-which-sky-a-map-shows.md): map remasters that set their own sky use the Standard one, and VR
  does.

## Context

The Standard sky marched its clouds for every pixel above the horizon, before the first ray, also behind walls: 1.6 ms
of an 18 ms frame at 4K on an RTX 5090, on a map where a few windows show the sky. With cloud shadows on it also baked
two whole lighting grids in every frame, 0.66 ms at any resolution. The Enhanced sky does neither.

## Decision

1. **The last frame says where the sky is seen.** The camera rays that miss already note their frame's number for the
   cloud smoother. A small pass reduces that to 8 x 8 pixel tiles, and the march leaves out a tile without sky within
   two tiles of where that part of the view was (the camera's turn is taken out).
2. **Sky that has just come into view** takes the clouds of the small dome picture that reflections use, for one frame,
   and the smoother does not blend with them.
3. **A frame bakes the part of the grids that is due** when each slice is to be new 30 times a second. The wind moves
   the clouds 0.7 m in that time and a voxel is 50 m wide. A change of weather or sun still bakes everything at once.
4. Without a record of the last frame (after a pause of the path tracer, at a new resolution, in VR) everything is
   marched.

`rtx.atmosphere.cloudRenderVisibleOnly` and `rtx.atmosphere.cloudVoxelGridBakeInterval` bring the old way back.

## Consequences

Measured on gm_csgoagency with its remaster's own sky (RTX 5090, DLSS Performance, milliseconds of GPU time a frame, five
launches at 4K and four at 1080p):

| | Published package | Now |
|---|---:|---:|
| 4K, clouds of the picture | 1.61 to 1.74 | 0.28 to 0.34 |
| 4K, light of the clouds | 0.52 to 0.55 | 0.36 to 0.48 |
| 1080p, clouds of the picture | 0.57 and 0.61 | 0.29 and 0.32 |
| 1080p, light of the clouds | 0.51 and 0.53 | 0.36 and 0.38 |

These passes overlap with the primary rays, so a frame gains less than the rows suggest. Turned on and off five times
within one launch at 4K, both changes made the whole frame's work on the card 1.0 ms (10th percentile) to 1.3 ms (median)
shorter, where a few windows show the sky. Under open sky the march costs what it did.
