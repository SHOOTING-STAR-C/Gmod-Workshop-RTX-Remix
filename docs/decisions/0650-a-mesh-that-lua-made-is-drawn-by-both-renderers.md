# 0650. A mesh that Lua made is drawn by both renderers

- **Status** Accepted 2026-12-29, PR #64 review.
- **Scope** The [engine guard](../../engine_guard/README.md) (`mesh_fields.cpp`), package only.
- **Goes with** [0599](0599-source-materials-on-the-live-device.md) and
  [0640](0640-rtx-does-not-depend-on-the-switch.md).

## Context

Lua's `Mesh(material)` gives a mesh the vertex fields that the material reads at that moment. RTX's fixed shaders and
Source's read different ones, for example a colour here and tangents there. Before each draw the shader API compares the
mesh with the material, and when one field is missing it draws nothing. In the game five of six kinds of such meshes were
gone after a switch: those made in RTX in Source, and those made in Source back in RTX. So imported props without a normal
map vanished in Source, a prop spawned in Source vanished in RTX, and other add-ons' meshes did the same. `Mesh()` without a
material was not affected. The pull request had this fault as well.

## Decision

1. **From the first switch on a missing field no longer keeps a mesh from being drawn.** The runtime does not need the
   comparison: it reads a missing field as zero, or as white in the fixed pipeline. A normal map is flat without
   tangents, until the add-on makes its mesh anew. The Model Hotloader does so for its props.
2. **The bone weights are still compared.** They are counted in the same function, and a model without enough of them
   would lie in a heap.
3. **Two single bytes of `shaderapidx9.dll` change, in memory:** the operand of one comparison and the distance of one jump.
   Both are found by the code around them, exactly once, and have to lead to the same answer. The public, dev and x86-64
   builds have the same code. In another build nothing changes, and the console says so.
4. **Not before the first switch.** Until then RTX draws and leaves out exactly what it did without the switch.

## Alternatives considered

- **`Mesh()` in Lua without the material:** its fields suit both renderers for the usual shaders. It would also take the
  second set of texture coordinates from meshes that have one, and make every such mesh in RTX larger.
- **Fields for both renderers in every mesh,** decided natively: the same cost, and it changes RTX without a switch.
- **Having add-ons make their meshes anew:** only the package's own could be told.

## Consequences

- The game's own meshes pass the same function. None was seen that is drawn now and should not be.
- A mesh whose material uses vertex colours but that has none is black in Source. In RTX's fields such a material asks for
  them, so this needs a mesh that was made for another material.
