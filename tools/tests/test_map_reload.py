"""ADR 0660: no command of an RTX map pack that an anti-cheat takes for a cheat's reaches a multiplayer game, and what it
does is in the spawn menu's bar. The shipped companion file runs under LuaJIT, on another player's server through the
real client bootstrap."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

import test_server_invisible

REPO = Path(__file__).resolve().parents[2]
HARNESS = Path(__file__).with_name('map_reload_harness.lua')
SHIPPED = REPO / 'companion/nativeloader/lua/autorun/!nativeloader_map_reload.lua'
BOOTSTRAP = REPO / 'loader/client/bootstrap.lua'
LUAJIT = shutil.which('luajit') or next((str(p) for p in [
    Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
] if p.is_file()), None)
# What the map packs on the Workshop register, as read on 2026-12-29 from the 28 that have Lua: the reload command, and the
# prefixes of the others.
RELOADS = ('abmrtx agrtx ahrtx aptrtx brrtx cctrtx cfrtx crnrtx cvartx djgrtx frartx gbrtx gfrtx ggrtx gtartx l3rtx '
           'mercury_rtx mhrtx mprtx ofrtx strtx theater_rtx thrrtx vprtx').split()
OTHERS = ('light_scale', 'lights', 'lights_debug', 'status', 'sun', 'time')


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class MapReloadTests(unittest.TestCase):
    def run_case(self, scenario, names=()):
        result = subprocess.run([LUAJIT, str(HARNESS), str(SHIPPED), str(BOOTSTRAP), scenario, ','.join(names)],
                                cwd=REPO, capture_output=True, encoding='utf-8', errors='replace', timeout=20)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS ' + scenario, result.stdout)

    def test_single_player_keeps_the_command_and_has_the_menu_entry(self):
        self.run_case('single')

    def test_on_the_players_own_server_only_the_packs_command_goes(self):
        self.run_case('own_server')

    def test_reload_errors_and_repeated_registrations(self):
        self.run_case('own_server_again')

    def test_client_autoruns_nested_pack_paths_and_the_supplied_menu_bar(self):
        for scenario in ('own_server_paths', 'remote_paths', 'own_server_bar'):
            with self.subTest(scenario=scenario):
                self.run_case(scenario)

    def test_a_pack_whose_own_folder_registers_it(self):
        # Cathedral of Mercury and Korolevskiy Theater: <name>_rtx/runtime.lua, not the autorun.
        for scenario in ('single_folder', 'own_server_folder', 'remote_folder'):
            with self.subTest(scenario=scenario):
                self.run_case(scenario)

    def test_another_players_server_never_hears_of_it(self):
        for scenario in ('remote', 'remote_two_packs', 'remote_other_map', 'remote_no_spawn_menu'):
            with self.subTest(scenario=scenario):
                self.run_case(scenario)

    def test_a_pack_that_registers_as_the_map_starts(self):
        self.run_case('own_server_late')
        self.run_case('remote_late')

    def test_other_verified_commands_do_not_become_menu_actions(self):
        self.run_case('remote_unrelated')

    def test_a_server_that_has_the_pack_too(self):
        for scenario in ('guest', 'guest_of_a_pack', 'guest_with_the_pack'):
            with self.subTest(scenario=scenario):
                self.run_case(scenario)

    def test_every_published_pack(self):
        self.run_case('remote_names', [prefix + '_reload' for prefix in RELOADS])

    def test_the_entry_rests_while_source_draws(self):
        self.run_case('source')
        self.run_case('remote_source')

    def test_nothing_without_rtx_and_nothing_but_the_file_in_the_server_realm(self):
        self.run_case('rtx_off')
        self.run_case('server_realm')

    def test_it_is_in_place_before_a_pack_registers(self):
        # Both the game and the bootstrap run the shared autoruns by name, in lower case.
        self.assertLess(SHIPPED.name, '0')
        self.assertEqual(SHIPPED.name, SHIPPED.name.lower())

    def test_no_other_name_of_a_pack_matches_nova_defender(self):
        signatures = test_server_invisible.nova_signatures()
        if signatures is None:
            self.skipTest('out/server-invisible/nova-defender is not present')
        for prefix in RELOADS + ['bmrtx']:
            for name in OTHERS:
                for signature in signatures:
                    self.assertNotIn(signature.lower(), f'{prefix}_{name}')
        for prefix in RELOADS:
            self.assertEqual({s for s in signatures if s.lower() in prefix + '_reload'}, {'x_reload'})


if __name__ == '__main__':
    unittest.main()
