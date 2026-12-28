# 0631. Share character damage masks with Source

28 December 2026 UTC. PR #64 review. Field branch only.

A shot on an imported model already paints one mask per affected part. Source
used an unsplit hardware skinning index buffer, and the pixel shader did not
sample those masks. Preserving the instance alone left the clothing intact.

The hotloader asks for posed CPU vertices for a Source instance with an active
damage mask so it can draw the existing cut and lining ranges. The next pose
after a clear can use hardware skinning again. Other instances and the RTX
stream keep their existing paths.

Only a marked draw with a programmable base texture requests a separate
pixel shader variant. It uses the original base colour UVs and a private
sampler beyond the game's 16 slots. Apply the mask before lighting and defer
the discard until the end of the shader so derivatives remain valid. Reuse
the same render-thread updates, lifetimes and stale-handle checks. An unmarked
draw restores the normal program even when the material is unchanged.

The change preserves model files, material identities and the user's global
skinning setting. See the [native source record](../../packages/model-hotloader/source/Source.md)
and [runtime changes](../../runtime/README.md).
