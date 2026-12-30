# 0669. Share one camera decision across the depth clear

30 December 2026 UTC. PR #72, issue #65. Amends [0659](0659-a-second-camera-is-no-sign-of-a-3d-sky.md).

## Context

The camera list and the depth-clear check disagreed about which draws have a camera.
A skinned weapon or a blended effect without depth writes could consume a depth clear.
That could hide the world on the next frame, or discard evidence of a real 3D sky.

## Decision

Runtime patch 0254 passes the optional position already used for sky classification to
`SourceSkyCamera`. An empty position leaves the clear pending for the next eligible draw.
There is no second test of the view matrix and no second list of exclusions to maintain.

## Verification

`test_source_sky` exercises both errors over successive frames. It also checks identity
transforms, offscreen targets, blending with depth writes, and unblended draws without
depth writes. The last two still provide a camera.
