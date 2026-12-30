# 0666. Pause the guest's map pack while Source draws

30 December 2026 UTC. PR #73. Extends [0664](0664-one-map-reload-per-click.md)
and points 3 and 6 of [0643](0643-the-order-and-the-limits-of-a-switch.md).

## Context

When two players have the same pack, the guest can run the host's copy and then
the subscribed copy. Both versions of Flatgrass use the same `CFRTX` table.
The subscribed pack updates its `ApplyEngineSettings` function and registers it
in the guest's private hook table. The host's renderer controller still sees
the original callback. Its ownership check correctly leaves the map alone.
The reload finishes before the switch, but the map keeps applying RTX settings
in Source.

## Decision

Keep one renderer controller. The second copy listens for renderer changes in
the guest's environment and uses the same map ownership check there. It pauses
a matching map and resumes only the one it paused. A pack already in stock mode
is skipped. At shutdown it releases the stock flag without replaying materials.

## Consequences

No extra poll, console variable or renderer request is needed. The host needs
no access to a guest's private hook table. The
[renderer harness](../../tools/tests/renderer_switch_harness.lua.md) uses the
real multiplayer bootstrap to check both kinds of guest.
