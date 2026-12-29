"""What Lua wrote on materials comes back after a renderer switch: the real script against materials that a reload resets."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / 'companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua'
LOCAL = Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs/LuaJIT/bin/luajit.exe'
LUAJIT = shutil.which('luajit') or (str(LOCAL) if LOCAL.is_file() else None)

GAME = r'''
CLIENT = true
file = { Exists = function(path, realm)
    assert(realm == "LUA")
    return path == "autorun/gm_x_rtx.lua" or path == "gm_x_rtx/cl_main.lua"
        or path == "autorun/example_rtx.lua" or path == "example_rtx/runtime.lua"
        or path == "autorun/overlay_rtx.lua"
end }
local meta, engine = {}, {}
meta.__index = meta
function FindMetaTable(name) return name == "IMaterial" and meta or nil end
function meta:GetName() return rawget(self, "name") end
function meta:GetInt(key) return engine[self.name].values[key:lower()] end
-- The game's vectors and matrices are objects that a script can change after it has handed them over.
local vector, matrix = {}, {}
vector.__index, matrix.__index = vector, matrix
local function set(kind) return function(self, other) assert(getmetatable(other) == kind) for i = 1, 3 do self[i] = other[i] end end end
vector.Set, matrix.Set = set(vector), set(matrix)
function Vector(x, y, z) return setmetatable({x or 0, y or 0, z or 0}, vector) end
function Matrix() return setmetatable({0, 0, 0}, matrix) end
function isvector(value) return getmetatable(value) == vector end
function ismatrix(value) return getmetatable(value) == matrix end
local function set(method, count)
    writers[method] = function(self, key, ...)
        local a = {...}
        local value = count and table.concat(a, " ", 1, count) or a[1]
        if method == "SetVector" or method == "SetMatrix" then value = table.concat(value, " ") end
        engine[self.name].values[key:lower()] = value
        log[#log + 1] = method .. " " .. self.name .. " " .. key
    end
end
writers, log = {}, {}
for _, m in ipairs({"SetTexture", "SetString", "SetInt", "SetFloat", "SetVector", "SetMatrix"}) do set(m) end
set("SetVector4D", 4)
writers.SetUndefined = function(self, key) engine[self.name].values[key:lower()] = nil end
writers.Recompute = function(self) engine[self.name].recomputed = engine[self.name].recomputed + 1 end
writers.SetShader = function(self, shader) engine[self.name].shader = shader end
nlengineguard = {SourceShadersV1 = function() end}
NativeLoaderRenderGuard = {MaterialWriters = writers}
function make(name, defaults) engine[name] = {defaults = defaults, values = {}, recomputed = 0} reload() return object(name) end
function object(name) return setmetatable({name = name}, meta) end
function reload()
    for _, m in pairs(engine) do
        m.values, m.shader, m.recomputed = {}, "file", 0
        for k, v in pairs(m.defaults) do m.values[k] = v end
    end
end
function value(name, key) return engine[name].values[key] end
function info(name) return engine[name] end
dofile(arg[1])
G = NativeLoaderRenderGuard
function write(source, mat, method, ...) G.MaterialWritten(mat, method, source, ...) writers[method](mat, ...) end
function switch(traced) reload() return G.ReplayMaterials(traced) end
'''


@unittest.skipUnless(LUAJIT, 'LuaJIT is not installed')
class MaterialWriteTests(unittest.TestCase):
    def lua(self, code):
        result = subprocess.run([LUAJIT, '-', str(SCRIPT)], input=GAME + code, text=True, capture_output=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        return result.stdout

    def test_another_add_ons_values_hold_in_both_renderers(self):
        self.lua(r'''
        local scope = make("models/scope", {["$basetexture"] = "file", ["$alpha"] = 1})
        write("lua/weapons/base/scope.lua", scope, "SetTexture", "$BaseTexture", "rt_scope")
        write("lua/weapons/base/scope.lua", object("models/scope"), "SetFloat", "$alpha", .5)
        write("lua/weapons/base/scope.lua", scope, "SetVector4D", "$tint", 1, 2, 3, 4)
        write("lua/weapons/base/scope.lua", scope, "SetFloat", "$alpha", .25)
        for _, traced in ipairs({false, true, false}) do
            local written, failed = switch(traced)
            assert(written == 1 and failed == 0)
            assert(value("models/scope", "$basetexture") == "rt_scope")
            assert(value("models/scope", "$alpha") == .25)
            assert(value("models/scope", "$tint") == "1 2 3 4")
        end
        ''')

    def test_each_material_keeps_its_own_vector(self):
        # Most scripts that tint many materials use one vector for all of them, and change it from one to the next.
        self.lua(r'''
        local colour, transform = Vector(), Matrix()
        for i = 1, 3 do
            local m = make("tinted" .. i, {})
            colour[1], colour[2], colour[3] = i, i * 2, i * 3
            transform[1] = i
            write("lua/x.lua", m, "SetVector", "$color2", colour)
            write("lua/x.lua", m, "SetMatrix", "$basetexturetransform", transform)
        end
        colour[1], transform[1] = 99, 99
        switch(false)
        for i = 1, 3 do
            assert(value("tinted" .. i, "$color2") == i .. " " .. i * 2 .. " " .. i * 3, value("tinted" .. i, "$color2"))
            assert(value("tinted" .. i, "$basetexturetransform") == i .. " 0 0")
        end
        -- A name can hold a vector, then a number, then a matrix.
        local m = object("tinted1")
        write("lua/x.lua", m, "SetFloat", "$color2", 5) switch(true) assert(value("tinted1", "$color2") == 5)
        write("lua/x.lua", m, "SetMatrix", "$color2", transform) switch(true) assert(value("tinted1", "$color2") == "99 0 0")
        write("lua/x.lua", m, "SetVector", "$color2", Vector(7)) switch(true) assert(value("tinted1", "$color2") == "7 0 0")
        ''')

    def test_values_made_for_path_tracing_never_show_in_source(self):
        self.lua(r'''
        local wall = make("map/wall", {["$basetexture"] = "brick", ["$color2"] = "0 0 0", ["$detail"] = "camo"})
        write("lua/gm_x_rtx/cl_main.lua", wall, "SetTexture", "$basetexture", "tags/wall_7")
        write("lua/example_rtx/runtime.lua", wall, "SetFloat", "$mock", 1)
        write("lua/remixlua/cl/cl_fix.lua", wall, "SetString", "$color2", "1 1 1")
        write("lua/patcher/addons/cl_arc9_camos.lua:76", wall, "SetUndefined", "$detail")
        switch(false)
        assert(value("map/wall", "$mock") == nil)
        assert(value("map/wall", "$basetexture") == "brick" and value("map/wall", "$color2") == "0 0 0" and value("map/wall", "$detail") == "camo")
        switch(true)
        assert(value("map/wall", "$mock") == 1)
        assert(value("map/wall", "$basetexture") == "tags/wall_7" and value("map/wall", "$color2") == "1 1 1" and value("map/wall", "$detail") == nil)
        -- The material editor's files are named after Remix here and there. It edits for both.
        write("lua/advmat/cl_71_rtx_source.lua:1081", wall, "SetTexture", "$basetexture", "edited")
        switch(false)
        assert(value("map/wall", "$basetexture") == "edited")
        ''')

    def test_a_texture_that_the_fixes_paint_anew_is_left_to_them(self):
        # The solid colour fixer runs again after every return. A bound target it has not painted again could be empty.
        self.lua(r'''
        local wall = make("map/white", {["$basetexture"] = "white"})
        write("lua/remixlua/cl/cl_fix_solid_color_materials.lua:239", wall, "SetTexture", "$basetexture", "rtx_solidcolor_map_white_rt")
        assert(switch(true) == 0 and value("map/white", "$basetexture") == "white")
        -- A remaster has put its own back over it: that is the value that counts.
        write("lua/gm_x_rtx/cl_main.lua:490", wall, "SetTexture", "$basetexture", "gm_x/white")
        write("lua/remixlua/cl/cl_fix_solid_color_materials.lua:239", wall, "SetTexture", "$basetexture", "rtx_solidcolor_map_white_rt")
        assert(switch(true) == 1 and value("map/white", "$basetexture") == "gm_x/white")
        ''')

    def test_the_last_writer_wins_in_path_tracing_and_the_other_one_in_source(self):
        self.lua(r'''
        local m = make("map/crate", {["$basetexture"] = "crate"})
        write("lua/autorun/paint.lua", m, "SetTexture", "$basetexture", "painted")
        write("lua/rtx_water/cl_core.lua", m, "SetTexture", "$basetexture", "tag")
        switch(false) assert(value("map/crate", "$basetexture") == "painted")
        switch(true) assert(value("map/crate", "$basetexture") == "tag")
        write("lua/autorun/paint.lua", m, "SetTexture", "$basetexture", "red")
        switch(false) assert(value("map/crate", "$basetexture") == "red")
        switch(true) assert(value("map/crate", "$basetexture") == "red")
        ''')

    def test_writes_come_back_in_their_order_with_the_methods_that_have_no_key(self):
        self.lua(r'''
        local m = make("!made", {})
        write("lua/x.lua", m, "SetShader", "UnlitGeneric")
        write("lua/x.lua", m, "SetTexture", "$basetexture", "a")
        write("lua/x.lua", m, "SetInt", "$flags", 32)
        write("lua/x.lua", m, "SetTexture", "$basetexture", "b")
        write("lua/x.lua", m, "SetUndefined", "$bumpmap")
        write("lua/x.lua", m, "Recompute")
        log = {}
        switch(false)
        assert(info("!made").shader == "UnlitGeneric" and info("!made").recomputed == 1)
        assert(log[1] == "SetInt !made $flags" and log[2] == "SetTexture !made $basetexture" and #log == 2)
        ''')

    def test_only_the_flags_that_lua_changed_come_back(self):
        # A shader sets flags of its own when it loads: here 4 with path tracing's fixed shaders and 8 with Source's.
        self.lua(r'''
        local m = make("hair", {["$flags"] = 4 + 256})
        local function family(flags) info("hair").defaults["$flags"] = flags + 256 end
        write("lua/x.lua", m, "SetInt", "$flags", bit.bor(value("hair", "$flags"), 32))    -- switches 32 on
        write("lua/x.lua", m, "SetInt", "$FLAGS", bit.band(value("hair", "$flags"), 255))  -- and 256 off
        write("lua/remixlua/x.lua", m, "SetInt", "$flags", bit.bor(value("hair", "$flags"), 1024))
        family(8) switch(false)
        assert(value("hair", "$flags") == 8 + 32, value("hair", "$flags"))
        family(4) switch(true)
        assert(value("hair", "$flags") == 4 + 32 + 1024, value("hair", "$flags"))
        family(8) switch(false)
        assert(value("hair", "$flags") == 8 + 32, "what tracing needs stays out of Source")
        write("lua/x.lua", m, "SetInt", "$flags", bit.band(value("hair", "$flags"), bit.bnot(32)))
        family(4) switch(true)
        assert(value("hair", "$flags") == 4 + 1024, "the last word on each flag counts")
        ''')

    def test_filename_fragments_do_not_identify_a_traced_material(self):
        self.lua(r'''
        for _, file in ipairs({"lua/entities/laser_remix/cl_init.lua", "lua/weapons/myrtxgun/init.lua",
                                "lua/autorun/overlay_rtx.lua", "lua/overlay_rtx/hud.lua",
                                "lua/patcher/myhud.lua", "lua/custom/cl_fix_solid_color_materials.lua:12"}) do
            local m = make(file, {["$basetexture"] = "base"})
            write(file, m, "SetTexture", "$basetexture", "screen")
            for _, traced in ipairs({false, true}) do
                switch(traced)
                assert(value(file, "$basetexture") == "screen", file)
            end
        end
        ''')

    def test_clearing_flags_leaves_all_other_materials_intact(self):
        self.lua(r'''
        local target = make("test", {["$flags"] = 4})
        local list = {}
        for i = 1, 120 do list[i] = make("tint" .. i, {}) end
        for i, m in ipairs(list) do write("lua/sign.lua", m, "SetFloat", "$alpha", i/120) end
        write("lua/test.lua", target, "SetInt", "$flags", 36)
        write("lua/test.lua", target, "SetUndefined", "$FLAGS")
        for _, traced in ipairs({true, false}) do
            local count, errors = switch(traced)
            assert(count == 121 and errors == 0 and value("test", "$flags") == nil)
            for i = 1, 120 do assert(value("tint" .. i, "$alpha") == i/120) end
        end
        write("lua/test.lua", target, "SetInt", "$flags", 8)
        write("lua/test.lua", target, "SetString", "$flags", "clear")
        switch(true) assert(value("test", "$flags") == "clear")
        ''')

    def test_flags_track_the_last_change_to_each_bit(self):
        self.lua(r'''
        local m = make("test", {["$flags"] = 0})
        write("lua/a.lua", m, "SetInt", "$flags", 1)
        write("lua/remixlua/cl/b.lua", m, "SetInt", "$flags", 0)
        write("lua/a.lua", m, "SetInt", "$flags", 2)
        switch(false) assert(value("test", "$flags") == 3)
        switch(true) assert(value("test", "$flags") == 2)
        -- A getter may fail on a material the engine retired. The unrelated tint must still come back.
        local other = make("tint", {})
        write("lua/x.lua", other, "SetFloat", "$alpha", .5)
        engine.test.defaults["$flags"] = "bad readback"
        local count, errors = switch(true)
        assert(count == 2 and errors == 1 and value("tint", "$alpha") == .5)
        ''')

    def test_a_write_that_fails_does_not_stop_the_others(self):
        self.lua(r'''
        local gone, fine = make("gone", {}), make("fine", {})
        write("lua/x.lua", gone, "SetFloat", "$alpha", 1)
        write("lua/x.lua", fine, "SetFloat", "$alpha", 1)
        local real = writers.SetFloat
        writers.SetFloat = function(self, ...) if self.name == "gone" then error("invalid material") end return real(self, ...) end
        local written, failed = switch(true)
        assert(written == 2 and failed == 1 and value("fine", "$alpha") == 1)
        assert(G.materialWrites.materials == 2 and G.materialWrites.replayed == 2 and G.materialWrites.failed == 1)
        ''')

    def test_a_repeated_write_makes_no_garbage(self):
        self.lua(r'''
        local m, v = make("hud", {}), Vector()
        write("lua/hud.lua", m, "SetVector", "$color", v)
        local function writes() for i = 1, 20000 do G.MaterialWritten(m, "SetVector", "lua/hud.lua", "$color", v) end end
        writes()
        collectgarbage() collectgarbage("stop")
        local before = collectgarbage("count")
        writes()
        -- (kilobytes: the smallest object there is would make over 300 of them, the compiler itself takes a few)
        assert(collectgarbage("count") - before < 20, collectgarbage("count") - before)
        ''')

    def test_it_stays_away_without_a_switch_and_without_rtx(self):
        game = GAME.split('G = NativeLoader')[0]
        for start in (game.replace('nlengineguard = {SourceShadersV1 = function() end}', 'nlengineguard = {}'),
                      'function NativeLoaderRTXStart() return false end\n' + game):
            result = subprocess.run([LUAJIT, '-', str(SCRIPT)], input=start + 'assert(NativeLoaderRenderGuard.MaterialWritten == nil)',
                                    text=True, capture_output=True, timeout=20)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == '__main__':
    unittest.main()
