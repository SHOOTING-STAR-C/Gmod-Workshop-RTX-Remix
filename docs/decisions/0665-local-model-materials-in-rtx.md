# 0665. Keep client-only material overrides in RTX

30 December 2026 UTC. PR #72, issue #68. Extends [0658](0658-the-material-says-what-a-tint-is-for.md).

## Context

The eight test plates use the same mesh and different materials created by Lua.
On the first RTX pass all eight showed the mesh's original tiles. Source showed the
custom textures, including the red tint on the first plate. The guard had recorded
the assignments, but only the Source pass used them when the engine reported empty
material names. The RTX runtime therefore saw the wrong material before it chose
which texels to tint.

## Decision

The entity draw fix already reads the entity index when refreshing the slot list.
Remember whether that index was `-1`. For these local models, consult the guard's
saved bindings in RTX as well as Source. Always prefer a nonempty engine value.
Keep the normal override cleanup after the draw and the existing half-second limit
on refreshing individual slots.

## Consequences

Networked props still skip the guard lookup in RTX and need no additional engine
calls. The [draw harness](../../tools/tests/entity_draw_harness.lua.md) covers the
fallback, a nonempty engine value, clearing both assignments and changing renderers.
