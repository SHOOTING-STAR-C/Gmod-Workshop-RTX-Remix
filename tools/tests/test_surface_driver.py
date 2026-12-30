"""The surface materials driver and its menu page under LuaJIT, without a game."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[2]
LUA = shutil.which('luajit') or str(Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe')
CL = REPO / 'packages/fixes/garrysmod/garrysmod/addons/remixbinary/lua/remixlua/cl'


class SurfaceDriverTests(unittest.TestCase):
    @unittest.skipUnless(Path(LUA).is_file(), 'LuaJIT unavailable')
    def test_the_driver_and_its_page(self):
        result = subprocess.run([LUA, str(REPO / 'tools/tests/surface_driver_harness.lua'),
                                 str(CL / 'cl_rtx_topbr_conversion.lua'), str(CL / 'cl_rtx_settings.lua')],
                                capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
