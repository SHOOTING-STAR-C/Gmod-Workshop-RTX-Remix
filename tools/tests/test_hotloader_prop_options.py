"""Detailed prop collision (CoACD) serves one import; the single hull is every import's default. A see-through prop is drawn in Source."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[2]
LUA = REPO / 'packages/model-hotloader/mmd_hotloader/lua/mmdhl'
HARNESS = REPO / 'tools/tests/hotloader_prop_options_harness.lua'
PROP_ENTITY = REPO / 'packages/model-hotloader/mmd_hotloader/lua/entities/mmdhl_prop/cl_init.lua'
# The entity as the game calls it, with the game's flags: an ordinary prop in two passes, a see-through one in the second
# alone, but for the view of a light's shadow, which is drawn before the picture and takes every prop for an opaque one.
SEE_THROUGH = r"""
ENT, passes = {}, {}
include = function() end
Color = function() end
render = { SetColorMaterial = function() end, DrawWireframeBox = function() passes[#passes + 1] = "box" end }
local ready = true
mmdhl = { props = { ScaleOf = function() return 1 end, DrawAsset = function(id, pos, ang, translucent)
    if ready then passes[#passes + 1] = translucent and "blended" or "solid" end
    return ready
end } }
dofile(arg[1])
local prop = setmetatable({ GetAssetID = function() return "a" end, GetPos = function() end, GetAngles = function() end,
    GetColor = function() end, OBBMins = function() end, OBBMaxs = function() end }, { __index = ENT })
local calls = {
    opaque = function() prop:Draw(0x00000009) end,          -- render, two passes
    second = function() prop:DrawTranslucent(-2147483639) end, -- see-through, two passes, render: 0x80000009 as a signed number
    alone = function() prop:DrawTranslucent(-2147483647) end,  -- see-through, render: 0x80000001
    unsigned = function() prop:DrawTranslucent(0x80000001) end,
    shadow = function() prop:Draw(0x40000009) end,
    halo = function() prop:Draw(0x00000001) end,            -- Entity:DrawModel ends here
}
local function drawn(...)
    passes = {}
    for _, call in ipairs({ ... }) do calls[call]() end
    return table.concat(passes, " ")
end
assert(drawn("opaque", "second") == "solid blended", "an ordinary prop")
assert(drawn("alone") == "blended", "path traced as before: its opaque parts would be solid")
NativeLoaderRasterActive = true
assert(drawn("opaque", "second") == "solid blended", "an ordinary prop in Source, not twice")
assert(drawn("alone") == "solid blended", "in Source a see-through prop has only this pass")
assert(drawn("unsigned") == "solid blended", "the same flags as an unsigned number")
assert(drawn("alone", "alone") == "solid blended solid blended", "also in a second view of the frame")
assert(drawn("shadow", "alone") == "solid solid blended", "a light's shadow is drawn before the picture")
assert(drawn("alone", "halo", "alone") == "solid blended solid solid blended", "a halo between two views")
ready = false
assert(drawn("alone") == "box", "a frame marks it while it loads")
print("PASS")
"""


def luajit():
    found = shutil.which('luajit')
    local = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
    return found or (str(local) if local.is_file() else None)


class HotloaderPropOptionsTests(unittest.TestCase):
    @unittest.skipUnless(luajit(), 'LuaJIT is not installed')
    def test_detailed_collision_is_not_a_remembered_default(self):
        result = subprocess.run([luajit(), str(HARNESS), str(LUA / 'props/library.lua'), str(LUA / 'library.lua')],
                                cwd=REPO, capture_output=True, encoding='utf-8', errors='replace', timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS: detailed collision serves one import', result.stdout)

    @unittest.skipUnless(luajit(), 'LuaJIT is not installed')
    def test_a_see_through_prop_is_drawn_in_source(self):
        # The colour tool's render mode takes Draw away; the opaque parts were gone with it.
        result = subprocess.run([luajit(), '-', str(PROP_ENTITY)], input=SEE_THROUGH, capture_output=True,
                                encoding='utf-8', errors='replace', timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('PASS', result.stdout)

    def test_the_importer_combo_follows_its_setting(self):
        ui = (LUA / 'ui.lua').read_text(encoding='utf-8')
        start = ui.index('local function convarChoices(')
        body = ui[start:ui.index('\nend\n', start)]
        # The combo shows a value the setting took elsewhere (the single hull after an import).
        self.assertIn('combo.Think=function', body)
        self.assertIn('GetConVar(cvar):GetString()', body)


if __name__ == '__main__':
    unittest.main()
