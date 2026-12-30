# 0660. A map pack's reload command stays off servers

- **Status** Accepted 2026-12-29, the user's direction: "Try to do a RTX package side fix instead of updating all of them,
  this way we only need 1 update."
- **Scope** The companion's
  [`!nativeloader_map_reload.lua`](../../companion/nativeloader/lua/autorun/!nativeloader_map_reload.lua.md), and one condition in
  its [renderer controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua.md). Package only: no change
  of the loader, of a binary or of a map pack.
- **Amends** [ADR 0343](0343-the-rtx-package-is-server-invisible.md), point 8: another package's command that matches an
  anti-cheat's signature is no longer left to its author. **Extends**
  [ADR 0361](0361-reload-map-remasters-from-the-menu-bar.md) to every map pack.

## Context

Nova Defender, an anti-cheat for Garry's Mod servers, looks through a player's console commands and takes each one with
`x_reload` in its name for a cheat's. It asks the admins or bans, as the server has it set. Since ADR 0343 the RTX package
has no such command itself. The map packs are Workshop items of their own: of the 28 that have Lua, 26 register
`<prefix>rtx_reload` on their own map, and no other name of theirs meets any of Nova Defender 1.12.0's 255 signatures.

The package runs a pack's Lua on other players' servers ([ADR 0336](0336-rtx-packages-lua-and-debugging-in-multiplayer.md)). Since
[ADR 0364](0364-the-server-view-is-a-live-window-on-the-game.md) a server's Lua gets its answers without our commands, but
only in the public build of the game, and not when a server starts with Lua that the filter does not know.

Measured on 2026-12-29 with a dedicated server, an untouched Nova Defender 1.12.0, `sv_allowcslua 0` and the pack of
gm_flatgrass, which registers `cfrtx_reload`:

| Game | RTX package | In the command table that a server's Lua gets | Heard by a `concommand.Add` that the server replaced | Reported by Nova Defender |
|---|---|---|---|---|
| x86-64 branch | published | `cfrtx_reload` | `cfrtx_reload` | **`cfrtx_reload`**, within seconds |
| x86-64 branch | with this change | nothing | nothing | nothing |
| public build | published | nothing | `cfrtx_reload` | nothing |
| public build | with this change | nothing | nothing | nothing |

In each run Nova Defender reported a command that the test registered after half a minute, so it had looked.

## Decision

1. **On another player's server the command is never registered.** The packs' Lua runs in an environment of its own there.
   The companion's file runs in it first and puts a command library in front of the packs that keeps such a name to
   itself. Neither the game's command table nor a `concommand.Add` that a server's Lua has replaced ever has it. Every other
   command passes unchanged.
2. **In any other multiplayer game the command is taken out** of the table when the spawn menu's bar is built, and once more
   after the map's start, if its function comes from a map pack's file. That is before Nova Defender's first look, which
   waits until the player is authenticated.
3. **What it does is in the spawn menu's bar:** RTX Remix > **Reload \<map\> RTX**, for every pack and in single-player too, as
   ADR 0361 gave it to gm_poolrooms. It answers again after five seconds, since a pack that is reloaded twice within
   three seconds does the work twice. It rests while Vanilla (Source) draws, as the packs do, and a switch to Vanilla in
   the middle of a reload waits for the pack, as at the start of a map
   ([ADR 0643](0643-the-order-and-the-limits-of-a-switch.md), point 3).
4. **In single-player the command stays.** No server looks there, and the packs' authors use it.

## Alternatives

- **A new upload of each pack:** 26 uploads of 0.4 to 3.8 GB, 53 GB in all, which their subscribers download again.
- **The same in the client module's initializer:** it is embedded in a binary, which would have to be built and stored anew. The
  companion's Lua reaches the same environment first.
- **Another name for the command on servers:** it would have to stay clear of every list that an anti-cheat has or will
  have, for something that a menu does as well.
- **Hiding all of the packs' commands from every build:** the filter of ADR 0364 depends on the build of the game. This does not.

## Consequences

- One update of the RTX package covers all packs, those made later included. A pack may keep its command.
- An anti-cheat that takes offence at another name of a pack needs one word in the companion's file.
- A guest without RTX who joins a player's own server gets that player's packs from the server, and the package's Lua does
  nothing there. The same holds for a dedicated server that was given a pack's Lua by hand, and for a start without RTX on
  a server that allows a player's Lua.
