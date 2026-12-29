# 0630. Keep live map effects through a renderer switch

28 December 2026 UTC. Accepted with pull request #64 and corrected in its review.

The previous fallback treated a DX9 map like an offscreen camera, suppressing
cracks on existing panes. A renderer switch also called water shutdown, losing
contacts and in-flight effects. Neither effect needs a new simulation.

- Draw the original panes, rims, wire, impact stars and mesh debris with
  matching [Source atlases](../../tools/glass/source_textures.py.md). Keep
  the traced texture identities for RTX and the simple fallback for fixed
  shader camera targets.
- Release traced water material overrides, categories and options before the
  shader change. Let the map draw its own reflective and refractive surfaces.
  Keep the plane objects, contact tracking, native solver and wet marks alive.
  Render spray and bubbles with Source materials where the game throws no splash
  of its own ([0644](0644-one-splash-per-hit-in-source.md)). Only the older Lua
  solver draws wakes for recent impacts, 32 at most, and only under ragdolls,
  people and blasts over the water. A return reapplies the current water options.
  Disabling water or leaving the map still performs a full stop.
- Preserve Source's own map decals. Request model decals during a DX9 visit and
  restore the previous value on exit. A renderer switch never replays damage.
  Marks on props, NPCs and ragdolls do not survive a switch: the engine removes
  the decals of every model when it reads the materials again.

The [field report](../handover/sm3-review-64.md) describes the visual checks.
