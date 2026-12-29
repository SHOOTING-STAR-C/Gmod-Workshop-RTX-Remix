# 0644. One splash for each hit in Source

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** RTX Water's Lua
  ([cl_core.lua](../../packages/fixes/garrysmod/garrysmod/addons/rtx_water/lua/rtx_water/cl_core.lua.md)), package only.
- **Changes** [0630](0630-keep-live-map-effects.md): which splashes and rings RTX Water draws in Source.
- **Goes with** [0632](0632-source-simulation-draws.md), decision 3.

## Context

RTX Water hides the game's own splash while RTX draws and throws its own. In Source both appeared. Hiding the game's
there too was tried first and left hits without any splash: far shots, shots thinned out in a burst (20 % of a
pistol's), other players' shots on servers without the package. It also hid Sandbox's emitter effect "Water splash",
which uses the same picture.

## Decision

1. **In Source nothing of the game's is hidden.** Where the game throws a splash, RTX Water throws none: every shot,
   whoever fired and however far away, heavy things and players who dive. It learns of the last two from the game's
   splash sound. Ragdolls, people and light things get none from the game, so they have RTX Water's. Waves, sounds and
   wet marks are the same in both renderers.
2. **Once a frame, for the player's eye.** Over water the game draws the mirror and the refraction into targets of their
   own before the view, and under water it draws two views to the screen. What goes by the eye runs once, in the first
   view that goes to the screen.
3. **The map's water stays until path tracing is asked for.** The switch says so a fifth of a second before. RTX Water
   makes everything ready then, and binds its materials in the first `PreRender` after the request. One more frame is
   rasterised with them, a white sheet for a lake, and the runtime does not show it
   ([0649](0649-a-switch-shows-no-half-made-picture.md)). The one after it is traced.
4. **Source gets the solver's coarsest meshes,** because it shows only the heights of the waves.

## Consequences

- Shots and heavy crates in Source look as in the game without the package.
- Spray, mist and blood of RTX Water have the light of their place in Source. In the dark they do not glow.
- The heights are the same bit for bit on coarse and fine meshes (24,262,400 compared). An update at High makes 0.30 MB
  of mesh data instead of 3.38. Ultra keeps its meshes, for it simulates finer waves.
- `RTXWater_StateChanged(now, before)` also runs with `now` nil when Source takes over, and `RTXWater.IsCalm()` is true
  while Source draws. `RTXWater.GetState()` keeps answering what is set.
- Known limits: behind a pane of `func_reflective_glass` RTX Water's spray and wet marks are missing. When Source takes
  over, the lake is missing for one picture. A blast in the water shows the game's column and RTX Water's white water,
  as in RTX.
- In RTX nothing changes: the same calls as before in 3,686 frames of each of six configurations.

Tested without the game. Which things get the game's splash was read in the public build's `server.dll` and
`client.dll`.
