# 0662. Every surface of a map is drawn, however many share a material

29 December 2026 UTC. GitHub issue 67.

## Context

On a Workshop map with large halls, large parts of the floor, walls and ceiling were invisible with RTX and there in
Source. Its props and every collision were there.

The engine draws a map's surfaces in groups of one material on one lightmap page. `Shader_DrawChainsStatic` writes the
indices of a group into a buffer of 32,768. When a group does not fit, it draws what it has and starts again with that
group. When the group alone does not fit, it says "Too many faces with the same material in scene!", to developers only,
and returns: this group and every one after it are missing. The same happens after 255 changes of the vertex buffer in one
pass. The game stays below both limits, for it draws what the player can see. RTX has the whole map drawn in every view,
so that light can come from everywhere. Two of that map's materials need 45,453 indices there, one of its floors 47,028
over its lightmap pages ([research](../RESEARCH.md#what-one-group-of-a-maps-surfaces-may-hold)).

## Decision

The engine guard divides such a group for the engine. In a Remix start the one call of that function goes through
`world_batches::draw`. It cuts the chain of a large group where one of the engine's blocks of 15 surfaces ends, into parts
of at most 10,922 triangles, and calls the engine's function with the parts in the group's place. A list of more than 250
groups goes in several calls, which keeps the changes of the vertex buffer below their limit. Afterwards the engine's list
is as it was.

- A map without such a group and with a short list is drawn as before. The guard only reads two numbers of each group.
- A group is divided only when the numbers the engine keeps for it are those of the surfaces found. Surfaces that the
  engine draws one after the other are left to it.
- The engine counts a group's triangles in 16 bits. A group of 8,192 surfaces or more is counted again.
- The call is changed only when it, both messages and each place that says how the list is laid out are in `engine.dll`
  exactly once. The public, dev and x86-64 builds all qualify. Otherwise the game draws as it always did, and
  `nlengineguard.world_batches` says why.
- `-nl_world_batches_off` leaves the engine as it is for one start.

## Considered

- **Drawing only what is visible** would bring back the dark rooms and missing reflections that the whole-map drawing is
  there for.
- **A larger index buffer.** The render thread's context answers 32,768 as a constant, and the number of indices of a
  draw is kept in 16 bits.
- **The engine's own slow path** (`mat_forcedynamic`) draws each surface by itself. It has no limit, but every surface is
  a new mesh for the ray tracer in every frame.

## Consequences

Such a map is complete with RTX, for 1 more draw for each 10,922 triangles. The engine's limit for decals, 128 kinds in
one pass, is another one and stays.
