# 0655. Preserve model decals during a live shader change

29 December 2026 UTC. PR #64. Amends [0630](0630-keep-live-map-effects.md) and
[0649](0649-a-switch-shows-no-half-made-picture.md).

## Context

The engine's material reload requests a clear of all model decals. Unlike clipped world
decals, marks attached to live models do not need new lightmap coordinates. Imported
clothing already has a separate damage mask.

## Decision

While the render queue is drained for a live family change, keep the model renderer's
existing lists. The guard checks the version, type and table of `VEngineModel016`. Its
global clear is held only on the owner thread during the material reload. A missing or
changed interface keeps the engine's usual behaviour. The original slot is restored
before rendering resumes.

The initial refresh, ordinary map clean-up and per-instance removal still reach the
engine. There is no shot history, repeated damage or synthetic impact. This preserves
the location on the model even when it moves. The player's model decal drawing setting
still determines visibility in RTX.

The [guard tests](../../engine_guard/tests/test_material_mode.cpp) check that both live
directions preserve the lists and that ordinary clears and an unrecognised interface
continue to work.
