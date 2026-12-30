# 0663. Check the current draw after a material reload

30 December 2026 UTC, PR #72. Amends [0658](0658-the-material-says-what-a-tint-is-for.md)
and [0662](0662-every-surface-of-a-map-is-drawn.md).

## Context

The guard can see the same material address, parameter array, count and first and last
objects after a reload. The middle parameter may have changed. A HUD can also bind
Sobel between a shader switch and the event that clears the guard's caches.

On a map, 4,096 faces of 18 vertices make 65,536 triangles. The engine records zero
for that group. Checking for overflow only from 8,192 faces misses it.

## Decision

- Cache the meaning of each material variable's 16-bit name symbol. The draw reads
  the current list and validates its variables before returning a tint or pupil size.
  Independent atomic bytes keep the callback free of waits between rendering threads.
- At every Sobel binding check the live shader mode. Keep the fast path for ordinary
  materials. The guard's off switch and Source rendering still work.
- A byte can name up to 255 vertices, giving at most 253 triangles per face. Recount
  from 260 faces, the first possible overflow, and check a nonempty chain whose face
  count reads zero. Give each part its actual tail. Discard a proposed split when
  a block, face or count is inconsistent.

## Consequences

This adds a walk of potentially large groups and of the parameters on draws the runtime
asks about. The engine still receives the original list for an ordinary short pass.
The new regression cases are in the [guard tests](../../engine_guard/README.md) and the
[HUD harness](../../tools/tests/render_guard_harness.lua.md).
