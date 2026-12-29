# Main menu and SM3 hold

27 December 2026 UTC · Codex · Local branch `codex/agency-sm3` in
`out/worktrees/rt28`. The owner reported a background without buttons at
startup after the [Agency fixes](agency-sm3-report.md).

## Branches

The owner asked to withdraw the SM3 push and keep the development version
and subsequent fixes in the main game. Revert `9a81092ee` on GitHub retains
history and restores the exact tree of `cd86009b8`, before the nine commits
through `3fbae6bf6`. The ordinary published RTX switch remains. The unrelated
main checkout drafts were preserved. Both publisher hooks reported `held`.
Keep the [Workshop hold](../decisions/0362-a-hold-keeps-the-workshop-item-as-it-is.md).

Continue on this development branch. The revert is already a descendant
of the initial SM3 commits. A later merge of this branch alone would omit
parts of the feature. When the owner approves integration, first account
for the revert on an integration branch and check the resulting tree.

## Local fix

[The menu module](../../engine_guard/material_mode.cpp) selects the registered
fixed unlit material for the HTML page while tracing. It leaves normal
Source resolution in place. See [ADR 0601](../decisions/0601-main-menu-material.md)
and [measurements](../RESEARCH.md#main-menu-on-startup-27-december-2026-utc).
There is no browser reset or cache deletion.

Evidence below is relative to the primary checkout's `out/sm3`.

- `main-menu/owner` contains the original field logs. In `main-menu/runs`,
  `menu02` reproduced the blank menu on a private game. The engine reported
  `Unknown command "menu_reload"`. In `menu03` the page reported `state=complete`.
  In `menu04` changing the timing of the initial switch alone left the page
  blank. The shader lookup recorded `g_premultiplied phase=1 matched=0`.
- `menu05/screenshot-1.png` through `screenshot-3.png` showed the menu
  after the material change. The game exited normally with zero Lua errors.
  These were private startup checks with no map. The owner then deferred
  further in-game testing.
- The server/menu guard built from `7da42e8c1` matched the tested executable
  image. The client guard stayed byte-identical. The local package is
  `0.0.0-dev.20261227125542+d99c0767` in `menu-release/package`. Its SHA-256 is
  `e80d676182416d2c25799e4a4fc2fac64a6e3fe56714c0cdffbc6c7b13d60ebe`.
  All 2,698 payloads verified. Only `gmsv_nlengineguard_win64.dll` changed
  from `f3abc78e`. Defender cleared the archive and 2,700 unpacked files.
  Keep the local archive and `menu-release/deployment` backups.
- The local install selected generation 238 over generation 237. Only
  the menu guard was replaced. Activation selected `d99c0767`, all 4,282
  files matched and the next dry run was unchanged. See
  `menu-release/deployment/verified.json` and `main-menu/git-main/verified.json`.
  No game was started for this deployment.

## Next check

On the next testing day, check the 4K startup, open Start New Game and
return to the menu after a map in each renderer. Keep the owner's add-ons
and graphics settings. The new startup fix has not yet been checked in
the field game.
