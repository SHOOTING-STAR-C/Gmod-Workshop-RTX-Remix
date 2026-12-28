"""Run Life settings recovery in fresh Lua realms using both production adapters."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[2]
ADDON = REPO / 'packages' / 'model-hotloader' / 'mmd_hotloader'
MODULES = ADDON / 'lua' / 'mmdhl'
HARNESS = Path(__file__).with_name('hotloader_settings_recovery.lua')
LUAJIT = shutil.which('luajit')
if not LUAJIT:
    exe = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
    if exe.is_file():
        LUAJIT = str(exe)


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class SettingsRecoveryTests(unittest.TestCase):
    def run_cases(self, *cases):
        for case in cases:
            with self.subTest(case=case):
                result = subprocess.run(
                    [LUAJIT, HARNESS.as_posix(), MODULES.as_posix(), case],
                    capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=60,
                )
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn('PASS ' + case, result.stdout)

    def test_production_adapter_respects_silence_and_exact_voice_and_skin_paths(self):
        self.run_cases('silent', 'names', 'preassigned')

    def test_new_percentages_survive_reload_and_old_switches_remain_switches(self):
        self.run_cases('sliders', 'roundtrip', 'legacy', 'values', 'slider')

    def test_deferred_eeer_migration_keeps_old_records_and_explicit_choices(self):
        self.run_cases('explicit', 'migration', 'eyes')

    def test_failed_writes_retry_without_losing_choices_or_repeating_successful_saves(self):
        self.run_cases('savemigration', 'savechoices', 'savelocal')

    def test_response_range_and_air_events(self):
        self.run_cases('motion', 'wire', 'volley')

    def test_old_physics_and_injury_hooks_preserve_the_owner(self):
        self.run_cases('clamp', 'injury')

    def test_options_previews_and_host_permissions_in_both_menus(self):
        self.run_cases('page')


class RecoveryCatalogTests(unittest.TestCase):
    def test_local_profile_names_and_control_messages_in_all_languages(self):
        """Include keys built by the face profile list and the active settings page."""
        modes = ('default', 'dynamic', 'wince', 'grit', 'gasp', 'shout', 'subtle', 'expressive')
        keys = {'life.profile.' + key for key in modes}
        for path in ('life.lua', 'life_ui.lua', 'active_ui.lua', 'life_client.lua'):
            text = (MODULES / path).read_text(encoding='utf-8')
            keys.update(k for k in re.findall(r"L\(?'(life\.[a-z0-9_.]+)'", text) if not k.endswith('.'))
        reference = {}
        for lang in ('en', 'fr', 'ja', 'ko', 'ru', 'zh-cn', 'zh-tw'):
            path = ADDON / 'resource' / 'localization' / lang / 'mmdhl.properties'
            seen = set()
            for line in path.read_text(encoding='utf-8-sig').splitlines():
                key, _, value = line.partition('=')
                if not key.startswith('mmdhl.') or key[6:] not in keys:
                    continue
                key = key[6:]
                self.assertNotIn(key, seen, f'{lang} duplicate {key}')
                self.assertTrue(value.strip(), f'{lang} empty {key}')
                seen.add(key)
                fields = sorted(re.findall(r'\{\w+\}', value))
                if lang == 'en':
                    reference[key] = fields
                self.assertEqual(fields, reference[key], f'{lang} placeholders {key}')
            self.assertEqual(keys, seen, lang)


if __name__ == '__main__':
    unittest.main()
