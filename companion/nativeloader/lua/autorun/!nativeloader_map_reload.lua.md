# !nativeloader_map_reload.lua

Keeps the reload command of RTX map packs off servers and gives every pack a **Reload \<map\> RTX** entry in the spawn
menu's bar, under **RTX Remix**.

**Why.** ([ADR 0660](../../../../docs/decisions/0660-a-map-packs-reload-command-stays-off-servers.md)) Each map pack registers
a console command `<prefix>rtx_reload` on its own map. Nova Defender, an anti-cheat that servers run, looks for `x_reload`
in the names of a player's console commands, takes each of these for a cheat's, and can ban the player. The packs are
Workshop items of their own. This file spares each of them an update, and covers packs made later.

**How it works**

| Where | What happens |
|---|---|
| Another player's server | The verified multiplayer initializer ([`bootstrap.lua`](../../../../loader/client/bootstrap.lua.md)) runs the packs' Lua in an environment of its own. This file runs there first and puts a command library of its own in front of the packs. A name with `x_reload` in it is kept here and goes no further: no command table, no `concommand.Add` that a server's Lua may have replaced, no engine command. Every other name is passed on as it is |
| The player's own server, or one that allows a player's Lua | The game runs the packs' autoruns itself. The command is taken out of the game's table when the spawn menu's bar is built, and once more a frame after the map's start. Nova Defender looks for the first time when the player is authenticated, which is later |
| A server that has the pack too | The server's copy of the command leaves the table as soon as the package's Lua runs. The entry reloads the player's own copy of the pack, if there is one |
| Single-player | The command stays, beside the menu entry |

Only a command whose function comes from a pack's file is taken: `autorun/<name>_rtx.lua` or the folder `<name>_rtx`. Another
add-on's command stays, whatever its name.

**The menu entry** calls the function that the pack registered, as the console would. It answers again after five seconds, and
for the first time five seconds after the map's start: most packs start three seconds after either, and another reload
before that would do the same work twice. A map without a pack has no entry, and no menu for it.

**Vanilla (Source).** While it draws, the packs rest and the entry is grey. A switch to it that is asked for in the middle of a
reload waits until the pack has started, else the pack would start in Source. For that the entry leaves the end of its five
seconds in the table of the controller in charge, `NativeLoaderRenderer.mapReloadEnds`
([`nativeloader_renderer.lua`](client/nativeloader_renderer.lua.md)). A guest of a host with this package may run the host's
controller; its table is the one thing that both copies see.

**Inputs and outputs.** Nothing to call and nothing to set. The parts of names are in `TAKEN_FOR_CHEATS`: add one when an
anti-cheat takes offence at another name of a pack. The entry's text is translated
([`companion/i18n`](../../../i18n/README.md)). No exit code.

**Side effects.** None on disk. In the server realm it only sends itself to the clients.

**Limits.** A guest without RTX who joins a player's own server gets that player's packs from the server, and nothing of this
file runs there. The same holds for a dedicated server that someone gave a pack's Lua by hand, and for a start without RTX on a
server that allows a player's Lua: the older packs register their command there.

Tests: [`test_map_reload.py`](../../../../tools/tests/test_map_reload.py.md).
