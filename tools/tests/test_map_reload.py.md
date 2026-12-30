# test_map_reload.py

Tests of [`!nativeloader_map_reload.lua`](../../companion/nativeloader/lua/autorun/!nativeloader_map_reload.lua.md)
([ADR 0660](../../docs/decisions/0660-a-map-packs-reload-command-stays-off-servers.md)): the reload command of an RTX map pack
never reaches a multiplayer game, where Nova Defender takes its name for a cheat's, and what it does is in the spawn menu's
bar.

The shipped file runs under LuaJIT in [`map_reload_harness.lua`](map_reload_harness.lua.md), on another player's server
through the real `loader/client/bootstrap.lua`.

| Test | What it holds |
|---|---|
| `test_single_player_keeps_the_command_and_has_the_menu_entry` | The console command is there, and the entry reloads the pack, with its new code when its file was loaded again |
| `test_on_the_players_own_server_only_the_packs_command_goes` | The pack's command leaves the table; another add-on's of such a name and the pack's other commands stay; a rebuilt menu has the entry |
| `test_a_pack_whose_own_folder_registers_it` | The same on all three routes for a pack like Cathedral of Mercury, whose `<name>_rtx/runtime.lua` registers the command |
| `test_another_players_server_never_hears_of_it` | Neither the command table nor a replaced `concommand.Add` ever has the name, in any spelling; every other command arrives whole, also at a function that the server puts in place later; the game's library is untouched; one click reloads once, and none while the pack still starts; the renderer switch is told; two packs on one map share the entry; no entry without a pack; a game mode without a spawn menu |
| `test_a_pack_that_registers_as_the_map_starts` | The same for a pack that registers in `InitPostEntity` |
| `test_a_server_that_has_the_pack_too` | One entry reloads the player's own pack when present. A new menu bar keeps the handler and the five-second wait. |
| `test_other_verified_commands_do_not_become_menu_actions` | The command suffix and the callback's source must both match a map reload. |
| `test_reload_errors_and_repeated_registrations` | A broken callback is reported, another pack still runs and immediate and deferred replacements stay on the menu. |
| `test_client_autoruns_nested_pack_paths_and_the_supplied_menu_bar` | Both loading paths recognize nested and hyphenated pack scripts. A replacement menu bar works before it becomes the global bar. |
| `test_every_published_pack` | All 24 reload commands of the published packs |
| `test_the_entry_rests_while_source_draws` | Grey and without effect in Vanilla (Source), back with path tracing |
| `test_nothing_without_rtx_and_nothing_but_the_file_in_the_server_realm` | The RTX gate, and the server realm |
| `test_it_is_in_place_before_a_pack_registers` | The file's name sorts before every pack's |
| `test_no_other_name_of_a_pack_matches_nova_defender` | `x_reload` is the only one of Nova Defender 1.12.0's 255 signatures that a published pack's command meets. Skipped without the public checkout under `out/server-invisible/nova-defender` |

```powershell
python -m unittest test_map_reload   # from tools\tests; part of tools\test.ps1
```

Needs LuaJIT (skipped without it). Writes nothing. Exit code 0 when all pass.
