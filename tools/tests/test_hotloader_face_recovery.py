"""Cross the real Life client boundary with old and current native interfaces."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest


ROOT = Path(__file__).resolve().parents[2]
CLIENT = ROOT / 'packages/model-hotloader/mmd_hotloader/lua/mmdhl'
HARNESS = Path(__file__).with_name('hotloader_face_recovery.lua')
LOCAL = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
LUAJIT = shutil.which('luajit') or (str(LOCAL) if LOCAL.is_file() else None)


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class FaceRecoveryTests(unittest.TestCase):
    def scenario(self, name):
        proc = subprocess.run([LUAJIT, HARNESS, CLIENT, name], cwd=ROOT,
                              encoding='utf8', errors='replace', capture_output=True, timeout=15)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        self.assertIn('PASS ' + name, proc.stdout)

    def test_editor_only_reports_accepted_values_and_can_disable_one_slot(self):
        self.scenario('editor')

    def test_settings_reach_the_writer_once_and_disabling_releases_the_hands(self):
        self.scenario('controls')

    def test_mouth_maps_and_overrides_follow_exact_models_across_reload(self):
        self.scenario('profiles')

    def test_incompatible_legacy_slots_and_failed_saves_cannot_replace_local_choices(self):
        self.scenario('inherited')

    def test_rapid_reenable_does_not_inherit_an_unwanted_map(self):
        self.scenario('toggle')

    def test_engine_bubbles_when_rtx_water_is_absent_or_declines(self):
        self.scenario('bubbles')

    def test_stages_and_tools_reserve_the_right_regions(self):
        self.scenario('ownership')

    def test_out_motion_uses_a_valid_version_even_when_the_bridge_changes(self):
        self.scenario('versions')

    def test_a_profile_only_native_keeps_styles_without_a_dead_editor(self):
        self.scenario('partial')

    def test_older_natives_never_receive_an_unknown_setting(self):
        self.scenario('legacy')


if __name__ == '__main__':
    unittest.main()
