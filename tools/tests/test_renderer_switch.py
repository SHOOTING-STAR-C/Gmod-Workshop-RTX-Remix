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
    def test_menu_choice_and_independent_session_visibility(self):
        script = CONTROL.parents[2] / 'nativeloader/menu/renderer.lua'
        code = r'''
        MENU_DLL = true
        local playing, loading, rtx, writes, payload, installed = false, false, true, 0
        function IsInGame() return playing end
        function IsInLoading() return loading end
        function IsValid(x) return x ~= nil end
        function isbool(x) return type(x) == "boolean" end
        function isfunction(x) return type(x) == "function" end
        util = { TableToJSON = function(t) payload = t return "{}" end }
        pnlMainMenu = {Call = function(_, code) installed = code end}
        timer = {Create = function(_, _, _, f) f() end}
        local function launch(value)
            if value ~= nil then assert(isbool(value)) rtx, writes = value, writes+1 end
            return rtx
        end
        dofile(arg[1])
        assert(not payload.available and installed:find("native%-loader%-diagnostics"))
        nlengineguard = { LaunchRTXV1 = launch }
        local m = NativeLoaderMapRenderer
        m.Install()
        assert(payload.available and payload.rtx and not payload.hidden and not payload.debugHidden)
        m.Choose("0") assert(writes == 0)
        m.Choose(false) assert(writes == 1 and not payload.rtx)
        m.Hide(true) assert(payload.debugHidden and not payload.hidden)
        m.Hide(false) assert(payload.hidden and payload.debugHidden)
        playing = true m.Choose(true)
        playing, loading = false, true m.Choose(true)
        assert(writes == 1 and not rtx)
        loading = false m.Install()
        assert(not payload.rtx and payload.hidden and payload.debugHidden)
        NativeLoaderMapRenderer, rtx = nil, true
        dofile(arg[1])
        assert(payload.rtx and not payload.hidden and not payload.debugHidden)
        NativeLoaderMapRenderer.Hide(false)
        assert(payload.hidden and not payload.debugHidden)
        '''
        result = subprocess.run([LUAJIT, '-', str(script)], input=code, text=True, capture_output=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)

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
        for case in ('profiles', 'launch', 'vanilla', 'old', 'normal', 'own', 'map', 'rapid', 'shutdown', 'queued', 'busy', 'sm3', 'reversed',
                     'reenter', 'turnaround', 'timings', 'dx9', 'leaving', 'agency', 'agency-leave',
                     'agency-stock', 'agency-other', 'agency-replaced', 'agency-changed',
                     'tags', 'tags-flat', 'tags-expired', 'tags-paused', 'tags-leave', 'tags-error', 'tags-unrelated'):
            with self.subTest(case=case):
                done = subprocess.run([LUAJIT, str(HARNESS), str(CONTROL), case], timeout=10,
                                      capture_output=True, text=True)
                self.assertEqual(0, done.returncode, done.stderr + done.stdout)
                self.assertIn('PASS ' + case, done.stdout)
