# 0630. Keep live map effects through a renderer switch

28 December 2026 UTC. PR #64 review. Field branch only.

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
  Render spray and bubbles with Source materials. At most 32 recent impacts
  supply visible wakes. A return reapplies the current water options. Disabling
  water or leaving the map still performs a full stop.
- Preserve Source's own map decals. Request model decals during a DX9 visit and
  restore the previous value on exit. A renderer switch never replays damage.

The [field report](../handover/sm3-review-64.md) describes the visual checks.
