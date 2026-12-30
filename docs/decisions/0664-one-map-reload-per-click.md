# 0664. Keep one map reload in progress across menu rebuilds

30 December 2026 UTC, PR #73. Amends [0660](0660-a-map-packs-reload-command-stays-off-servers.md).

## Context

When host and guest have RTX, the guest keeps the first renderer controller. The local
menu's environment can see the host's globals, but the controller cannot see a new global
written by the menu. Both copies can build the menu bar, in either order.

## Decision

The menu and the active controller share the five-second deadline on `NativeLoaderRenderer`.
The switch waits for the restart even when the map hook disappears during it. Once the
runtime has accepted a switch to Source, a click cannot start a reload.

On a rebuilt bar the guest's own pack keeps priority. Both loading paths check that the
name ends in `rtx_reload` and that the function comes from a map pack's Lua. A tool with
a similar command keeps its normal action.

## Consequences

There is still one entry on the bar. If a pack never reports its start, the switch proceeds
at the deadline. Single-player keeps the console command. No loader or map pack update is required.
