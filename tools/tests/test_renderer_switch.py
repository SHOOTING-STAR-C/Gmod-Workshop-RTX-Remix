"""Run the in-game renderer controller with simulated game and render threads under LuaJIT."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[2]
CONTROL = REPO / 'companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua'
HARNESS = Path(__file__).with_name('renderer_switch_harness.lua')
LOCAL = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
LUAJIT = shutil.which('luajit') or (str(LOCAL) if LOCAL.is_file() else None)


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class RendererSwitchTests(unittest.TestCase):
    def test_switch(self):
        for case in ('vanilla', 'old', 'normal', 'own', 'map', 'rapid', 'shutdown', 'queued', 'busy', 'sm3', 'reversed',
                     'reenter', 'turnaround', 'timings', 'dx9', 'leaving', 'agency', 'agency-leave',
                     'agency-stock', 'agency-other', 'agency-replaced', 'agency-changed'):
            with self.subTest(case=case):
                done = subprocess.run([LUAJIT, str(HARNESS), str(CONTROL), case], timeout=10,
                                      capture_output=True, text=True)
                self.assertEqual(0, done.returncode, done.stderr + done.stdout)
                self.assertIn('PASS ' + case, done.stdout)
