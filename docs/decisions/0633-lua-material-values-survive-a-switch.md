# 0633. What Lua wrote on materials survives a renderer switch

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Package only.
- **Goes with** [0597](0597-in-game-renderer-switch.md), [0634](0634-textures-stay-through-a-switch.md) and
  [0643](0643-the-order-and-the-limits-of-a-switch.md).

## Context

A change between the two shader families makes the game load every material again (`ReloadMaterials`). Each comes back
as its `.vmt` file, or as the values it was created with. Everything Lua wrote on it since is gone: the picture in a
weapon's scope, text screens, tints, blood colours, a map remaster's textures, one material of three remasters that
nothing else restored. Most add-ons write such a value once.

## Decision

1. **The render guard reports each write** of an `IMaterial` setter that it lets through, with the file of the caller. A
   new script keeps the last write of each value per material and repeats them after each reload, in their order
   ([`_nativeloader_material_writes.lua`](../../companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua.md)).
   Vectors and matrices are kept as copies: many scripts use one vector for all their materials.
2. **In the same picture.** The engine makes the materials anew at the start of a picture, after `Think`. The values are
   written in the `PreRender` of that very picture, before anything of it is drawn. `NativeLoaderShaderChanged` follows
   in the next `Think`, because a script may add hooks when it hears it.
3. **Values made for path tracing** come back with RTX only. They hold such things as the textures that stand for
   Remix's replacements. A file writes for path tracing when its path contains `rtx` or `remix` or lies in
   `lua/patcher/`, where the RTX fixes keep their patches of other add-ons. The Advanced Material Editor (`lua/advmat/`)
   writes for both renderers.
4. **Of `$flags` only the bits that Lua changed come back.** The two families set different bits there themselves.
5. **One script is left out:** `cl_fix_solid_color_materials.lua` paints a texture for each solid colour, and the fixes'
   material pipeline has it paint and bind them again after every return. With one of them in place already it would not
   see that it has to.

## Alternatives considered

- **Every add-on listens to `NativeLoaderShaderChanged`:** right for our own parts that build something, impossible for
  the hundreds of Workshop add-ons.
- **Reading all values before the reload and comparing:** the engine has no list of a material's variables for Lua, and
  what a shader set itself would be taken for the add-on's.

## Consequences

On a plain install about 1,600 materials are known after a map's start, and repeating their writes takes a few
milliseconds of a switch that stops the game anyway. Up to 16,384 materials are remembered. A write costs a few table
lookups more than before and leaves no garbage.

Not covered: values that native code writes, and pictures painted into render targets where the engine guard cannot keep
the textures ([0634](0634-textures-stay-through-a-switch.md)).
