"""Run the in-game renderer controller with simulated game and render threads under LuaJIT."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[2]
CONTROL = REPO / 'companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua'
HARNESS = Path(__file__).with_name('renderer_switch_harness.lua')
GUI = REPO / 'packages/fixes/garrysmod/garrysmod/addons/remixbinary/lua/remixlua/cl/cl_rtx_material_fixer.lua'
LOCAL = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
LUAJIT = shutil.which('luajit') or (str(LOCAL) if LOCAL.is_file() else None)


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class RendererSwitchTests(unittest.TestCase):
    def test_gui_backing_is_restored_without_repeating_the_material_scan(self):
        # Keep the actual material names and callbacks in the production file.
        # A missing backing leaves the console text visible over the live scene.
        code = r'''
        CLIENT = true
        local callbacks, config, textures, scans = {}, {}, {}, 0
        hook = { Add = function(event, id, fn) callbacks[event] = fn end }
        concommand = { Add = function() end }
        file = { Find = function() scans = scans + 1 return {}, {} end }
        function CreateClientConVar(name) config[name] = true end
        function GetConVar(name) return { GetBool = function() return config[name] end } end
        function Material(name)
            return {
                GetTexture = function() return name == "rtx/guiwhite" and "solid" or "error" end,
                SetTexture = function(_, key, value)
                    assert(key == "$basetexture")
                    textures[name] = value
                end,
            }
        end
        dofile(arg[1])
        callbacks.InitPostEntity()
        assert(scans > 0 and textures["vgui/white"] == "solid")
        local start = scans
        textures = {}
        callbacks.NativeLoaderRendererChanged(false)
        assert(not next(textures))
        callbacks.NativeLoaderRendererChanged(true)
        assert(textures["vgui/white"] == "solid" and textures["!VGUI_White"] == "solid")
        assert(textures["vgui/white_additive"] == "solid" and textures["vgui/black"] == "solid")
        config.rtx_fixgui = false
        textures = {}
        callbacks.NativeLoaderRendererChanged(false)
        callbacks.NativeLoaderRendererChanged(true)
        assert(not next(textures) and scans == start)
        '''
        result = subprocess.run([LUAJIT, '-', str(GUI)], input=code, text=True, capture_output=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)

    def test_switch(self):
        for case in ('vanilla', 'old', 'normal', 'own', 'map', 'rapid', 'shutdown', 'queued', 'busy', 'sm3', 'reversed',
                     'reenter', 'turnaround', 'timings', 'dx9', 'leaving', 'agency', 'agency-leave',
                     'agency-stock', 'agency-other', 'agency-replaced', 'agency-changed',
                     'tags', 'tags-flat', 'tags-expired', 'tags-paused', 'tags-leave', 'tags-error', 'tags-unrelated'):
            with self.subTest(case=case):
                done = subprocess.run([LUAJIT, str(HARNESS), str(CONTROL), case], timeout=10,
                                      capture_output=True, text=True)
                self.assertEqual(0, done.returncode, done.stderr + done.stdout)
                self.assertIn('PASS ' + case, done.stdout)
