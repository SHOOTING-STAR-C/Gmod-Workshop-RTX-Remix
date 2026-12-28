"""Execute body and stage regressions against the production Life modules."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest


REPO = Path(__file__).resolve().parents[2]
TESTS = REPO / 'tools' / 'tests'
FILES = REPO / 'packages' / 'model-hotloader' / 'mmd_hotloader' / 'lua' / 'mmdhl'
STUB = TESTS / 'hotloader_life_stub.lua'
LUAJIT = shutil.which('luajit')
if not LUAJIT:
    local = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
    if local.is_file():
        LUAJIT = str(local)


def scenes():
    """Add scenarios in the same Lua scope as the existing fake game, leaving its checks intact."""
    harness = (TESTS / 'hotloader_life_harness.lua').read_text(encoding='utf-8')
    extension = (TESTS / 'hotloader_motion_recovery.lua').read_text(encoding='utf-8')
    dispatch = 'STUB=arg[3]'
    if harness.count(dispatch) != 1:
        raise AssertionError('Life test harness dispatch changed')
    return harness.replace(dispatch, extension + '\n' + dispatch)


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class MotionRecoveryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.program = scenes()

    def run_cases(self, *names):
        for name in names:
            with self.subTest(scene=name):
                done = subprocess.run(
                    [LUAJIT, '-', 'motion_' + name, FILES.as_posix(), STUB.as_posix()],
                    input=self.program, capture_output=True, text=True, encoding='utf-8',
                    errors='replace', timeout=90,
                )
                self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
                self.assertIn('PASS motion_' + name, done.stdout)

    def test_carrier_opt_out_while_the_asset_identity_is_missing(self):
        self.run_cases('provisional')

    def test_passive_mode_and_mortality_have_independent_clocks(self):
        self.run_cases('passive', 'saved', 'headshot', 'zero_stages', 'release')

    def test_direct_hits_and_automatic_pulses_respect_their_limits(self):
        self.run_cases('priority', 'budget', 'crowd', 'retire', 'reclassify')

    def test_return_glance_waits_for_the_hand_and_keeps_manual_gaze(self):
        self.run_cases('return_glance')

    def test_witnesses_use_the_nearest_and_rotate_eligible_peers(self):
        self.run_cases('observers')

    def test_an_active_limit_change_resamples_focus_only_under_contention(self):
        self.run_cases('trim_focus')

    def test_direct_motion_stays_with_the_current_visible_target(self):
        self.run_cases('direct_view')

    def test_late_response_uses_every_slider_level(self):
        self.run_cases('percent', 'twitch', 'pressure')

    def test_directional_recoil_stays_internal_at_four_body_weights(self):
        self.run_cases('direction', 'joints')

    def test_contacts_apply_the_current_stage_before_dispatch(self):
        self.run_cases('wire_state', 'dispatch', 'first_snapshot', 'dispatch_local', 'contact_fade')

    def test_contacts_wait_only_for_the_same_carrier(self):
        self.run_cases('cold_contact', 'cold_identity', 'cold_limits')

    def test_queue_priority_and_voice_cancellation(self):
        self.run_cases('queue', 'listeners', 'booking')

    def test_motion_and_manual_choices(self):
        self.run_cases('quiet', 'choices', 'inputs', 'handling', 'rest_reflex')


if __name__ == '__main__':
    unittest.main()
