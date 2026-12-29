# 0632. Draw the existing simulations in Source

28 December 2026 UTC. Accepted with pull request #64. Amends
[0630](0630-keep-live-map-effects.md) and [0631](0631-source-impact-masks.md).
Decision 2 is replaced by [0645](0645-source-is-told-of-loose-glass-mesh-by-mesh.md).

## Findings

The original checks showed a masked draw, a cracked window and a splash.
Those observations did not prove that a hole was open, fragments were visible
or the simulated surface moved. The owner's screenshots prompted additional
tests with a backing card, a shattered tempered pane and a measured water impulse.

## Decisions

1. Keep every damage pass out of the whole-model Source index batch. The
   intact half must omit the triangles that the masked half draws. Otherwise
   uncut fabric sits behind each hole, even with the correct mask shader.
   The [existing layer rule](0464-a-layer-beneath-holes-and-where-a-cut-ends.md)
   still selects the real material underneath first. Where clothing stands in
   for a missing body, the default lining uses the character's own skin colour.
2. Read a bounded, immutable view of the glass bodies after the physics worker
   completes. The Source meshes reuse the native poses, seeded corners and UVs
   of the grains and the transforms of the falling plates. The moving, carried
   and settled bodies stay in the same physics world. Keep the RTX change lists
   for the path tracer. Source holds unchanged floor blocks and displays small
   grains with the most visible facet within 980 units. The traced path never
   requests this copy.
3. In Source, sample the native water solver's coarse and fine heights over
   the existing map water. Filter the surface height and slopes together,
   project the displacement into the reflection and refraction image, and
   protect foreground objects using depth at the displaced sample. Still
   water skips the dispatch. This is a screen-space effect over the engine's
   surface. Its silhouette remains the map's own. Only the older Lua solver
   keeps the timed wake fallback.

## Verification

Compare a single-player pistol impact in vanilla before and after a switch.
Check a coloured surface behind the fabric, then clear the damage. Confirm
that the surface vanishes at the repaired pixels. Separately, compare the
same two controlled hits, keeping the user's lining preference. For glass,
record the native and drawn counts and take pictures during flight and at
rest. For water, compare a fixed view before an impact, through the moving
wave and after return to RTX. See the [review notes](../handover/sm3-review-64.md).
