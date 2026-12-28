# 0627. Blend a constrained arm back from its measured position

28 December 2026 UTC · Accepted · RTX package

## Observation

The trials for [0622](0622-active-recovery-and-death.md) all returned control to
the NPC. Looking at individual joints revealed a sharp change in two cases on a
ledge. The physical arm had remained below the platform while the trunk stood.
Reconstructing the arm directly on its ideal joint simply moved the discontinuity
to the first frame of the blend.

## Decision

When a free, supported NPC reaches the end of a get-up with a large residual
position error, reuse the staged return from
[0562](0562-what-one-sees-of-a-character-never-jumps.md). Check clearance at
the actual destination first. Preserve the difference between the measured and
fitted positions at both ends of the transition and ease between them. Keep the
usual physical return for a body on target. A fresh hit can interrupt either
transition. A blocked trunk or a held character still waits.

The [active fixture](../../tools/tests/hotloader_active_harness.lua.md) checks
a blocked landing and the entire path of the returning hand.
