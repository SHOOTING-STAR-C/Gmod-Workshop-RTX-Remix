# 0648. A model file may end with its header

- **Status** Accepted 2026-12-29, PR #64 review.
- **Scope** The [engine guard](../../engine_guard/README.md) (`model_files.cpp`), package only.
- **Goes with** [0634](0634-textures-stay-through-a-switch.md): what a switch reads again.

## Context

The model cache (`datacache.dll`) looks behind the 64-byte header of a model's vertex file for the mark of compressed
data. The vertex file of Garry's Mod's own hands, `models/weapons/c_arms`, is 64 bytes long and all of it is header. So
each load of it reads four bytes that are not its own. Usually something lies there. Where the block is the last one
before memory that is not in use, the game ends (`datacache.dll+0x1ef95` on the public build).

Without a switch the files are loaded about once a map. A switch has the engine drop the vertex and mesh files of all
models and read them again, so each one takes the same small risk. One test game out of dozens ended that way, after 105
quick switches. The x86-64 branch compares sizes before the look. The public and the dev build do not.

## Decision

The guard changes the look in memory: at the start of a page it answers "not compressed" without reading there. That is
the only place where the four bytes can be missing while the header is there. Ten bytes go into the unused padding behind
the function, and one two-byte store at its start leads there, so a thread that is inside the function goes on
undisturbed. The function has to be there exactly once, byte for byte, padding included. Else nothing is changed and
`nlengineguard.model_files` says so. The three builds of December 2026 have the same bytes.

## Alternatives considered

- **Checking the size in the callers,** as the x86-64 branch does: six places in two builds with different registers, for
  the same effect.
- **Keeping model files through a switch:** both renderers need their own mesh data from them.

## Consequences

- A compressed model file whose data began exactly at a page would be taken for a plain one. The game for the PC has
  none.
- Tested with the function's own bytes and a pointer to a page without memory. That the crash is gone in the game cannot
  be shown by a test: it was seen once.
