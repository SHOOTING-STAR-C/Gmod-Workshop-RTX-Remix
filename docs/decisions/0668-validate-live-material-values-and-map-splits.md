# 0668. Validate material values and map splits before drawing

30 December 2026 UTC. PR #72. Extends [0663](0663-check-the-current-draw.md).

## Context

Lua can clear a material value with `SetUndefined` while the variable remains in the parameter list.
Reading its numeric storage can suppress the tint or close the pupil. Both module copies can reopen
on map changes. Repeating registration replaced a live callback briefly on every such open.

## Decision

Check the variable table through the last getter and verify the code of `IsDefined` before using it.
Read defined values only. Serialize registration and remember both successful outcomes. Retry a
failed attempt when the module opens again.

Prepare map splits before writing to the list. On a null or unreadable list entry the guard passes
the original call through. Structured exception handling covers only the speculative reads.
Each part gets its actual last block and vertex count, computed from the triangle and face counts.

## Verification

The tests cover undefined values that later become defined, changed or truncated getters, invalid
face pointers after a prospective cut, and the next valid draw. The shader, material and engine
checks also run against the three test builds with `NL_ENGINE_DLL` set.
