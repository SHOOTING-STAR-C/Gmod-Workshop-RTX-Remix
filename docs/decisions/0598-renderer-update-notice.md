# 0598. Announce the in-game renderer switch once

27 December 2026 UTC. Extends [the renderer switch](0597-in-game-renderer-switch.md) and
[the startup hint](0129-the-upscaling-hint-also-at-the-top-right.md).

Players who have already seen the guide need a way to discover the switch. Use the existing
dismissible notice on the first unobstructed map. It follows the spawn-menu binding and the
language of the RTX Remix tab. It leaves input alone and closes after 22 seconds. Defer the
ordinary GPU advice until the update is gone. A player with the GPU hint disabled still gets
the feature announcement.

Keep a local cookie for this announcement and player. A later package rebuild, reconnect or
new process must not show it again. Clearing the local cookie store resets that history.
Only record it during a visible paint while the player can see the game. Loading, the first-run
guide, an open menu and failed panel creation must not claim the announcement. Clients without
the renderer control never get it.

[Client implementation](../../companion/nativeloader/lua/autorun/client/nativeloader_upscaling_hint.lua.md)
and [lifecycle tests](../../tools/tests/companion_qol_harness.lua.md).
