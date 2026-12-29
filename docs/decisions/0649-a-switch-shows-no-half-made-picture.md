# 0649. A switch shows no half-made picture, and renews what keeps its light

- **Status** Accepted 2026-12-29, PR #64 review.
- **Scope** Runtime patch 0245 ([runtime/README.md](../../runtime/README.md)), the menu's
  [loading status](../../companion/nativeloader/lua/nativeloader/menu/loading_status.lua.md), the
  [engine guard](../../engine_guard/README.md) (`decal_cache.cpp`) and the RTX fixes'
  [wrapper for projected textures](../../packages/fixes/garrysmod/garrysmod/addons/remixbinary/lua/remixlua/cl/remixapi/wrappers/cl_remix_projectedtexture_wrapper.lua.md),
  package only.
- **Goes with** [0599](0599-source-materials-on-the-live-device.md), [0633](0633-lua-material-values-survive-a-switch.md)
  and [0634](0634-textures-stay-through-a-switch.md).

## Context

Three faults that only the game showed, all of them after a switch to Source or on the way there or back:

- **The map's graffiti and posters were nearly black,** and so were marks made in RTX. The engine clips a decal to its
  wall once and keeps the finished vertices, each with its place in the lightmaps. A reload of the materials lays the
  lightmaps out anew (with Source's shaders a wall with a bump map has four of them, with the fixed ones one). The engine
  then renews its overlays, and not that cache.
- **Lights that Lua makes with `ProjectedTexture`** (the MMD flashlight, other add-ons' lamps) lit nothing until their next
  `Update()`, which many add-ons call only when something about the light has changed.
- **The world was nearly black** in the picture that stands through the freeze on the way to Source, for 0.2 to 0.3
  seconds at each return, and for about 2.5 seconds when a map starts in Source. The fixed shaders read HDR lightmaps
  much too dark, and in these moments the picture is rasterised with them.

## Decision

1. **Decals.** After the reload the guard gives the finished vertices of every decal back to the engine's cache, with the
   steps by which the engine itself removes one. Each is made again at its next draw, with its place in the new
   lightmaps. The cache and the list of decals are found by the code of the two functions that use them, byte for byte
   but for addresses, which have to agree with each other. The public, dev and x86-64 builds have the same.
2. **Lua's lights.** The wrapper remembers each projected texture that Lua has updated, and updates it once more in
   Source, when the game's shadows are back on (`r_shadows`, about half a second after the materials). To the engine these
   lights are shadows, and an update before that counts for nothing.
3. **The last good picture stays.** The runtime does not present a rasterised frame whose world was drawn with path
   tracing's materials, so the window goes on showing the one before it, through the freeze as well, and at a map's start
   the loading picture. It knows them by their draws: Source's materials use shaders, the fixed ones hardly any.
   Everything else in such a frame happens as always. In one visit it leaves out ten seconds of pictures at most, not
   counting the freeze. A map that starts in Source needs three to six.
4. **The guard says whether Source's materials follow a request at all.** In a start without the switch (an unknown build
   of the game, a low DirectX level) they never do. These pictures are the only ones there, and are shown.
5. **The box with the loading status waits for Source's materials too** when a map starts in Source: its two steady
   seconds begin when they are there, or 20 seconds after the load.

## Alternatives considered

- **The same lightmap layout for both renderers:** path tracing would keep three lightmaps more for each wall that no ray
  reads, and the engine sorts surfaces by material, which differs anyway.
- **Loading a map with Source's materials when it starts in Source:** the RTX fixes, RTX Water and the remasters read a
  map's materials in its first seconds, and they know the fixed ones. That is a larger change.
- **Lua covers the picture.** Tried first, in two ways. When `PreRender` keeps the game from drawing, the screen is
  cleared: it was black instead of dark. A copy of the last picture drawn over it was black as well.

## Consequences

- Nothing moves on the screen for a fifth of a second longer at a return, where the world was dark before. A map that
  starts in Source shows its loading picture some seconds longer.
- A light that an add-on has changed and not updated on purpose is updated by a switch to Source.
