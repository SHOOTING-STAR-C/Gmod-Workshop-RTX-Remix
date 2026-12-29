# 0634. Textures stay loaded through a renderer switch

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** The engine guard, package only.
- **Goes with** [0599](0599-source-materials-on-the-live-device.md) and
  [0633](0633-lua-material-values-survive-a-switch.md).

## Context

`ReloadMaterials` without a name does more than its name says (public build 27128702, the same in dev and x86-64; RVAs
in [RESEARCH.md](../RESEARCH.md)). It drops every texture no material holds and reads it again with the materials,
releases all textures as for a lost device, makes the render targets anew and black, and reads all textures from disk a
second time. It also tells other copies of the game on the same desktop to give up theirs, and waits for them
([0647](0647-copies-of-the-game-leave-each-other-alone.md)).

- With 835 Workshop add-ons that was 2.5 of the 3.5 seconds of a switch.
- Render targets that Lua painted came back black: holes in clothing, the Bodygroup tool's masks, other add-ons'
  screens.
- The RTX fixes' texture tracker held on to the old copies, so each switch left one more full set of the scene's
  textures in memory until the map ended: 237, 423, 844 textures in two round trips.

The device is not lost at a switch, and no texture depends on the shader family.

## Decision

1. **During this one reload** the texture manager's four functions that release, restore and drop textures do nothing
   (`engine_guard/texture_keep.cpp`). Afterwards what is no longer used is dropped once.
2. **Only where the manager is recognised.** `IMaterialSystem::ReloadTextures` names it with 35 bytes that are the same
   in all three builds. Where they differ, the switch works as before, only slower.
3. **`-nl_reload_textures`** is the old way, for comparisons.
4. **Source's shadow depth passes are left out while RTX draws.** The device at DirectX level 95 makes the game draw up
   to eight passes a frame for projected lights, for shadow maps that no ray reads. The variable for them
   (`r_flashlightdepthtexture`) cannot follow the renderer, because changing it unloads every texture. The guard skips
   the client's function instead (`engine_guard/shadow_depth.cpp`).

## Consequences

| Switch, ms until the materials are ready | before | now |
|---|---|---|
| plain install, first / later | 2,812 / 1,300 to 1,600 | 2,828 / 1,220 to 1,470 on a busy machine |
| 835 Workshop add-ons, first / later | 6,672 / 3,640 to 4,090 | 4,000 / 1,060 to 1,340 |

One run each on the development and the x86-64 branch (gm_construct, 29 December): 2.4 to 2.5 seconds for the first
switch, 0.4 to 0.8 for later ones.

The first switch of a session is longer because Garry's Mod builds its DirectX 9 shaders then. Textures and what was
painted into render targets stay as they were, and their number no longer grows with each switch.
