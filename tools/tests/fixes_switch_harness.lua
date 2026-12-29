-- The RTX fixes across a change of renderer, under LuaJIT with stand-ins for the game: what Source must not show, what it
-- must show again, and what the return to path tracing has to do over. Usage: luajit <this> <scenario> <file>...
-- See the adjacent .md.
local scenario = arg[1]
local function check(value, message) if not value then error("FAIL " .. scenario .. ": " .. message, 2) end end
local function equal(a, b, message)
    if a ~= b then error("FAIL " .. scenario .. ": " .. message .. ": expected " .. tostring(b) .. ", got " .. tostring(a), 2) end
end
local function noop() end

-- The game ------------------------------------------------------------------------------------------------------------
CLIENT, SERVER = true, false
jit = jit or {}
local arch = jit
jit = setmetatable({ arch = "x64" }, { __index = arch })
function istable(v) return type(v) == "table" end
function isfunction(v) return type(v) == "function" end
function isstring(v) return type(v) == "string" end
function IsValid(v) return type(v) == "table" and v.valid ~= false and v.IsValid ~= false end
function AddCSLuaFile() end
function Msg() end
MsgC, MsgN, DebugPrint = Msg, Msg, Msg
local say = print
print = Msg
function math.Clamp(v, low, high) return math.min(math.max(v, low), high) end
function string.EndsWith(s, e) return s:sub(-#e) == e end
function string.Trim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
function tobool(v) return v == true or v == 1 or v == "1" end
function table.Empty(t) for k in pairs(t) do t[k] = nil end end
function table.Count(t) local n = 0 for _ in pairs(t) do n = n + 1 end return n end
function Color(r, g, b, a) return { r = r, g = g, b = b, a = a or 255 } end
color_white = Color(255, 255, 255)
function ErrorNoHalt(text) error(text) end
function SysTime() return os.clock() end

local Vec = {}
Vec.__index = Vec
function Vector(x, y, z) return setmetatable({ x = x or 0, y = y or 0, z = z or 0 }, Vec) end
Vec.__add = function(a, b) return Vector(a.x + b.x, a.y + b.y, a.z + b.z) end
Vec.__sub = function(a, b) return Vector(a.x - b.x, a.y - b.y, a.z - b.z) end
Vec.__mul = function(a, b) return Vector(a.x * b, a.y * b, a.z * b) end
function Vec:Set(v) self.x, self.y, self.z = v.x, v.y, v.z end
function isvector(v) return getmetatable(v) == Vec end
function ismatrix() return false end
function Matrix() return { Identity = noop, Translate = noop, Rotate = noop } end
function Angle(p, y, r)
    return { p = p or 0, y = y or 0, r = r or 0, Forward = function() return Vector(1, 0, 0) end, Up = function() return Vector(0, 0, 1) end }
end
angle_zero, vector_origin = Angle(), Vector()

local hooks = {}
hook = {
    Add = function(event, id, fn) hooks[event] = hooks[event] or {} hooks[event][id] = fn end,
    Remove = function(event, id) if hooks[event] then hooks[event][id] = nil end end,
}
-- An event reaches its callbacks in no order anybody may rely on: here forwards or backwards.
local backwards = false
function hook.Run(event, ...)
    local ids = {}
    for id in pairs(hooks[event] or {}) do ids[#ids + 1] = id end
    table.sort(ids, function(a, b) if backwards then return a > b end return a < b end)
    for _, id in ipairs(ids) do if hooks[event][id] then hooks[event][id](...) end end
end
local function attached(event, id) return hooks[event] ~= nil and hooks[event][id] ~= nil end

local now, timers = 0, {}
function CurTime() return now end
RealTime = CurTime
timer = {
    Simple = function(delay, fn) timers[#timers + 1] = { at = now + delay, fn = fn, left = 1 } end,
    Create = function(name, delay, left, fn) timers[name] = { at = now + delay, delay = delay, fn = fn, left = left } end,
    Exists = function(name) return timers[name] ~= nil end,
    Remove = function(name) timers[name] = nil end,
}
local function pass(seconds)
    local stop = now + seconds
    while true do
        local name, due
        for key, item in pairs(timers) do if item.at <= stop and (not due or item.at < due.at) then name, due = key, item end end
        if not due then break end
        now = math.max(now, due.at)
        if due.left == 1 then timers[name] = nil else due.at = due.at + due.delay end
        due.fn()
    end
    now = stop
end

local vars, commands, callbacks = {}, {}, {}
local function cvar(name)
    return { GetBool = function() return vars[name] ~= "0" and vars[name] ~= "" end, GetInt = function() return tonumber(vars[name]) or 0 end,
        GetFloat = function() return tonumber(vars[name]) or 0 end, GetString = function() return vars[name] end }
end
function CreateClientConVar(name, value) if vars[name] == nil then vars[name] = tostring(value) end return cvar(name) end
CreateConVar = CreateClientConVar
FCVAR_ARCHIVE = 0
function GetConVar(name) return vars[name] ~= nil and cvar(name) or nil end
cvars = { AddChangeCallback = function(name, fn) callbacks[name] = callbacks[name] or {} table.insert(callbacks[name], fn) end }
local function setvar(name, value)
    local old = vars[name]
    vars[name] = value
    if old ~= value then for _, fn in ipairs(callbacks[name] or {}) do fn(name, old, value) end end
end
function RunConsoleCommand(name, value)
    commands[#commands + 1] = name .. " " .. tostring(value)
    if value ~= nil then setvar(name, tostring(value)) end
end
concommand = { Add = noop }
local dataFiles = {}
file = { Exists = function(path, where) return where == "DATA" and dataFiles[path] == true end, Find = function() return {}, {} end }

-- Each change of shaders makes every material anew, from its file or from what it was made with: what Lua set since is gone,
-- until the companion's _nativeloader_material_writes.lua writes it again.
local materials, opened = {}, {}
local writes = dofile((arg[0]:match("^(.*[/\\])") or "") .. "material_writes_double.lua")
local IMaterial = {}
IMaterial.__index = IMaterial
function IMaterial:IsError() return self.own.missing == true end
function IMaterial:GetName() return self.name end
function IMaterial:GetShader() return self.own.shader or "VertexLitGeneric" end
for _, kind in ipairs({ "Int", "Float", "Vector", "String", "Texture" }) do
    IMaterial["Get" .. kind] = function(self, key)
        local v = self.set[key:lower()]
        if v ~= nil then return v end
        return self.own[key:lower()]
    end
    IMaterial["Set" .. kind] = writes.setter("Set" .. kind, function(self, key, value) self.set[key:lower()] = value end)
end
IMaterial.SetUndefined, IMaterial.Recompute = writes.setter("SetUndefined", noop), writes.setter("Recompute", noop)
-- Every map has a Lua state of its own.
local function newMap(source)
    hooks, timers, materials, opened, NativeLoaderRasterActive = {}, {}, {}, {}, source
    writes.newMap()
end
local function newMaterial(name, own)
    local m = setmetatable({ name = name, own = own or {}, set = {} }, IMaterial)
    materials[name:lower()] = m
    return m
end
function Material(name)
    opened[name:lower()] = true
    return materials[name:lower()] or newMaterial(name, { ["$basetexture"] = "file of " .. name })
end
function CreateMaterial(name, shader, values)
    local own = { shader = shader }
    for key, value in pairs(values or {}) do own[key:lower()] = value end
    return newMaterial(name, own)
end
local function newShaders(traced)
    for _, m in pairs(materials) do m.set = {} end
    NativeLoaderRenderGuard.ReplayMaterials(traced)
end

-- As the companion's controller does it (nativeloader_renderer.lua): the flag, then the event, then the shaders; and
-- back in the opposite order.
local function toSource() NativeLoaderRasterActive = true hook.Run("NativeLoaderRendererChanged", false) pass(0.05) newShaders(false) end
local function toTracing()
    newShaders(true)
    NativeLoaderRasterActive = false
    hook.Run("NativeLoaderRendererChanged", true)
    pass(0)
end
local function load(index)
    local source = assert(io.open(arg[index], "rb")):read("*a")
    -- Under the name that the game gives the file, which says whom a material's value is for.
    local name = arg[index]:gsub("\\", "/")
    source = source:gsub("!=", "~="):gsub("!(%s*[%w_%(])", "not %1"):gsub("&&", " and "):gsub("||", " or ")
        :gsub("DEFINE_BASECLASS%b()", "local BaseClass = baseclass"):gsub("%f[%w]continue%f[%W]", "")
    return assert(loadstring(source, "@lua/" .. (name:match(".*/lua/(.*)$") or name:match("[^/]+$"))))
end
render = setmetatable({}, { __index = function() return noop end })

local scenarios = {}

-- sv_remove_entities.lua: every player sees the mirror until that player selects RTX.
function scenarios.mirrors()
    CLIENT, SERVER = false, true
    local source, asked, calls = false, 0, 0
    nlengineguard = { SourceShadersV1 = function() asked = asked + 1 return source end }
    game = { SinglePlayer = function() return false end }
    local function person(host) return { IsListenServerHost = function() return host end } end
    local host, guest = person(true), person(false)
    local people, world = {}, {}
    local receive, bitValue
    util = {AddNetworkString = function(name) equal(name, "nl_mirror_view_v1", "registered mirror channel") end}
    net = {Receive = function(name, fn) equal(name, "nl_mirror_view_v1", "mirror receiver") receive = fn end,
           ReadBool = function() return bitValue end}
    local function report(ply, traced, bits) bitValue = traced receive(bits or 1, ply) end
    player = { GetHumans = function() return people end }
    ents = { FindByClass = function(class) equal(class, "func_reflective_glass", "looked for") return world end }
    local function mirror()
        local m = { hiddenFrom = {}, set = {}, GetClass = function() return "func_reflective_glass" end }
        function m:SetPreventTransmit(who, stop) calls = calls + 1 self.hiddenFrom[who] = stop self.set[who] = (self.set[who] or 0) + 1 end
        world[#world + 1] = m
        hook.Run("OnEntityCreated", m)
        return m
    end
    load(2)()
    hook.Run("OnEntityCreated", { GetClass = function() return "prop_physics" end })
    check(not attached("Think", "RTX_ReflectiveGlass"), "a map without a mirror looks at the renderer every tick")
    local first = mirror()
    pass(0)
    local function join(who) people[#people + 1] = who hook.Run("PlayerInitialSpawn", who) end
    join(host) join(guest)
    check(first.hiddenFrom[host] and first.hiddenFrom[guest] == nil, "the host hid a vanilla guest's mirror")
    report(guest, true, 2)
    check(first.hiddenFrom[guest] == nil, "bad mirror message changed the view")
    report(guest, true)
    check(first.hiddenFrom[guest] == true, "guest's traced picture kept the mirror")
    local before = calls
    report(guest, true)
    for _ = 1, 100 do hook.Run("Think") end
    equal(calls, before, "the filter is set again without a change")
    source = true hook.Run("Think")
    check(first.hiddenFrom[host] == false, "the host's Source view has no mirror")
    check(first.hiddenFrom[guest] == true, "the guest is sent the mirror once the host uses Source")
    -- Another guest, and the mirror a clean-up of the map makes, while the host uses Source.
    local late = person(false)
    join(late)
    check(first.hiddenFrom[late] == nil, "a guest who joins later lost a mirror")
    local second = mirror()
    pass(0)
    check(not second.hiddenFrom[host] and second.hiddenFrom[guest] and not second.hiddenFrom[late], "a new mirror in Source")
    source = false hook.Run("Think")
    check(first.hiddenFrom[host] and second.hiddenFrom[host] and first.hiddenFrom[guest], "path tracing with the mirror in view again")
    equal(first.set[guest], 1, "a guest's filter is set again whenever the host switches")
    report(guest, false)
    check(first.hiddenFrom[guest] == false and second.hiddenFrom[guest] == false, "guest's mirrors did not return")
    check(first.hiddenFrom[host] and not first.hiddenFrom[late], "guest changed another view")
    -- A dedicated server has no renderer. Guests still choose independently.
    hooks, world, people, nlengineguard = {}, {}, {}, nil
    load(2)()
    local third = mirror()
    join(guest)
    check(third.hiddenFrom[guest] == nil and not attached("Think", "RTX_ReflectiveGlass"), "a dedicated server")
    report(guest, true)
    check(third.hiddenFrom[guest], "dedicated guest requested RTX")
    report(guest, false)
    check(third.hiddenFrom[guest] == false, "dedicated guest requested Source")
end

-- sv_skybox_fix.lua: path tracing takes a drawn sky instead of GMod's painted one, but for the maps whose own sky is
-- there; Source gets the painted one back.
function scenarios.sky()
    CLIENT, SERVER = false, true
    local map, source = "gm_other", false
    game = { GetMap = function() return map end }
    local function start(name, guard)
        hooks, timers, commands, source = {}, {}, {}, false
        nlengineguard = guard ~= false and { SourceShadersV1 = guard ~= "no shaders" and function() return source end or nil } or nil
        vars.sv_skyname = name
        load(2)()
        hook.Run("PlayerInitialSpawn", {})
    end
    start("painted")
    equal(vars.sv_skyname, "sky_day01_01", "path tracing keeps the painted sky")
    source = true pass(1.1)
    equal(vars.sv_skyname, "painted", "Source has lost the map's sky")
    source = false pass(1.1)
    equal(vars.sv_skyname, "sky_day01_01", "path tracing after Source")
    -- One that a sky file or the player chose since then is left alone.
    source = true pass(1.1)
    vars.sv_skyname = "chosen" source = false pass(1.1)
    equal(vars.sv_skyname, "chosen", "a sky chosen meanwhile")
    start("sky_day02_01")
    equal(#commands, 0, "a map with a drawn sky")
    check(not timer.Exists("RTX_SkyboxFix"), "a map with a drawn sky looks at the renderer")
    map = "gm_construct"
    start("painted")
    equal(vars.sv_skyname, "painted", "the maps with a sky of their own")
    start("painted", false)
    equal(vars.sv_skyname, "painted", "without the engine guard")
    -- Where the switch could not be set up at all, nothing draws the painted sky's shader.
    start("painted", "no shaders")
    equal(vars.sv_skyname, "sky_day01_01", "without the game's shaders")
    check(not timer.Exists("RTX_SkyboxFix"), "a start without a switch looks at the renderer")
    map = "gm_other"
    start("painted", false)
    equal(vars.sv_skyname, "sky_day01_01", "a dedicated server")
    check(not timer.Exists("RTX_SkyboxFix"), "a dedicated server looks at a renderer")
end

-- cl_map_markers.lua: the cube at the first spawn point is there for Remix, which hides its texture.
function scenarios.markers()
    local drawn = 0
    bit = require("bit")
    game = { GetMap = function() return "gm_test" end }
    net = { Receive = noop }
    MATERIAL_TRIANGLES = 2
    mesh = setmetatable({}, { __index = function() return noop end })
    function Mesh() return { Draw = function() drawn = drawn + 1 end, Destroy = noop } end
    cam = setmetatable({}, { __index = function() return noop end })
    render = setmetatable({ GetColorModulation = function() return 1, 1, 1 end, GetBlend = function() return 1 end },
        { __index = function() return noop end })
    RTXMap = { Ready = function() return true end, Entities = function() return { { origin = Vector(1, 2, 3), angles = Angle() } } end }
    local make = Angle
    Angle = function(p, ...) return type(p) == "table" and p or make(p, ...) end
    local function frame() drawn = 0 hook.Run("PostDrawOpaqueRenderables") return drawn end
    load(2)()
    hook.Run("Initialize") pass(3)
    equal(frame(), 1, "path tracing draws the anchor")
    toSource()
    equal(frame(), 0, "Source shows the anchor cube")
    check(not attached("PostDrawOpaqueRenderables", "RenderMapMarkerMarkers"), "Source still calls the marker's draw")
    toTracing()
    equal(frame(), 1, "the anchor after the return")
    -- A map that starts in Source: not one frame of it, and the anchor on the first return.
    hooks, timers = {}, {}
    NativeLoaderRasterActive = true
    load(2)()
    hook.Run("Initialize") pass(3)
    equal(frame(), 0, "a map started in Source shows the cube")
    toTracing()
    equal(frame(), 1, "the anchor after a start in Source")
end

-- cl_fix_bft_materials.lua and cl_viewmodel_materials.lua: weapon materials changed for path tracing.
local function makeGun(name)
    local gun = { subs = {}, server = {}, model = "models/" .. name .. ".mdl", materials = { "guns/" .. name .. "_body", "guns/" .. name .. "_ch" } }
    function gun:GetModel() return self.model end
    function gun:GetMaterial() return "" end
    function gun:GetMaterials() return self.materials end
    -- What the client sets is its own: the getter goes on answering with the server's value.
    function gun:SetSubMaterial(slot, material) self.subs[slot] = material ~= "" and material or nil end
    function gun:GetSubMaterial(slot) return self.server[slot] or "" end
    newMaterial(gun.materials[1], { ["$blendtintbybasealpha"] = 1, ["$color2"] = Vector(0, 0, 0) })
    newMaterial(gun.materials[2], { ["$additive"] = 1 })
    return gun
end
function scenarios.weapons()
    vars.developer = "0"
    local gun, crossing, late = makeGun("first"), makeGun("crossing"), makeGun("late")
    local world = { gun }
    ents = { GetAll = function() return world end }
    LocalPlayer = noop
    load(2)()
    hook.Run("InitPostEntity") pass(2)
    local function of(weapon) return Material(weapon.materials[1]), Material(weapon.materials[2]) end
    local function fixed(weapon)
        local body, glow = of(weapon)
        return body.set["$blendtintbybasealpha"] == 0 and glow.set["$basetexture"] == "color/black" and weapon.subs[1] ~= nil
    end
    local function plain(weapon)
        local body, glow = of(weapon)
        return next(body.set) == nil and next(glow.set) == nil and weapon.subs[1] == nil
    end
    check(fixed(gun), "path tracing without the weapon fix")
    world[2] = crossing
    hook.Run("OnEntityCreated", crossing) -- its turn comes while Source draws
    toSource()
    check(plain(gun) and plain(crossing), "Source draws the materials as path tracing needs them, or not the weapon's glow")
    -- Nothing is changed while Source draws, whoever asks and whatever appears.
    world[3] = late
    hook.Run("OnEntityCreated", late) hook.Run("OnEntityCreated", gun) pass(1)
    RTXFixBFT.ProcessMaterial("guns/first_body") RTXFixBFT.ProcessMaterial("guns/late_body")
    check(plain(gun) and plain(late), "the fix works on Source's materials")
    toTracing()
    check(fixed(gun) and fixed(crossing), "the weapon turns black after a round trip")
    check(fixed(late), "a weapon that appeared in Source turns black after the return")
    -- A slot the server has dressed goes back to that.
    gun.server[1] = "server/paint"
    toSource()
    equal(gun.subs[1], "server/paint", "the server's material on the hidden slot")
    toTracing()
    check(fixed(gun) and fixed(late), "a second round trip")
    -- A map that starts in Source.
    newMap(true)
    world = { makeGun("third") }
    load(2)()
    hook.Run("InitPostEntity") pass(2)
    check(plain(world[1]), "a map started in Source")
    toTracing()
    check(fixed(world[1]), "its first return")
end
-- With the pipeline that both hand their materials to (cl_material_pipeline.lua). Its native half reads whole texture
-- files while the game waits: a weapon's worth of them at once, not those of every weapon that was ever held.
function scenarios.viewmodels()
    vars.developer, bit = "0", require("bit")
    game = { GetWorld = noop }
    util = { TableToJSON = noop }
    local gun = makeGun("first")
    local world = { gun }
    ents = { GetAll = function() return world end }
    local me = { GetViewModel = function(_, index) return index == 0 and gun or nil end, GetHands = noop, GetActiveWeapon = noop }
    LocalPlayer = function() return me end
    local native, categories = {}, {}
    MaterialPipeline = { ProcessPendingMaterials = function() return 0 end,
        ProcessMaterial = function(name) native[#native + 1] = name return true end }
    RemixCategoryManager = { AutoCategorizeMaterial = function(name) categories[name] = (categories[name] or 0) + 1 end }
    -- One of the pipeline's own fixers: it paints a texture for a material, which nobody else writes again.
    local painted = {}
    RTXFixSolidColor = { IsEnabled = function() return true end, ClearCache = function() painted = {} end,
        ProcessMaterial = function(name) painted[name] = true end }
    load(2)() load(3)() load(4)()
    local function play(seconds) for _ = 1, seconds * 10 do pass(0.1) hook.Run("Think") hook.Run("PostRender") end end
    hook.Run("InitPostEntity") play(2)
    -- Twenty weapons, one after the other, and a sticker that its weapon base sends once.
    for i = 1, 20 do gun.model, gun.materials = "models/w" .. i .. ".mdl", makeGun("w" .. i).materials play(1) end
    RTXViewModelMaterials.ProcessMaterial("Arc9/Sticker")
    equal(#native, 2 * 21 + 1, "each material goes through once")
    check(painted["guns/w20_body"] and painted["arc9/sticker"] and categories["arc9/sticker"] == 1, "a weapon's material without its fixes")
    local shown = makeGun("shown")
    toSource()
    native = {}
    gun.model, gun.materials = shown.model, shown.materials
    RTXViewModelMaterials.ProcessMaterial("arc9/other")
    local looks = RTXViewModelMaterials.GetStats().checks
    play(2)
    equal(RTXViewModelMaterials.GetStats().checks, looks, "the weapon in hand is looked at while Source draws")
    check(#native == 0 and not categories["guns/shown_body"] and not painted["guns/shown_body"], "Source's materials are looked at")
    check(next(Material("guns/w20_body").set) == nil and next(Material("guns/shown_body").set) == nil, "Source's materials are changed")
    toTracing()
    equal(#native, 0, "files read in the frame of the return")
    equal(Material("guns/w3_body").set["$blendtintbybasealpha"], 0, "a weapon that is not held turns black")
    play(2)
    equal(#native, 2, "files read after the return: the weapon in hand only")
    check(painted["guns/shown_body"] and categories["guns/shown_body"] == 1, "a material first met in Source")
    equal(Material("guns/shown_body").set["$blendtintbybasealpha"], 0, "a weapon first drawn in Source turns black")
    -- A weapon from before is drawn again: what the pipeline paints has to be painted again.
    native, painted = {}, {}
    gun.model, gun.materials = "models/w5.mdl", { "guns/w5_body", "guns/w5_ch" }
    play(1)
    check(#native == 2 and painted["guns/w5_body"], "a weapon from before the switch")
    -- The weapon that stays in hand all the while.
    toSource() toTracing()
    native, painted = {}, {}
    play(1)
    check(#native == 2 and painted["guns/w5_body"], "the weapon that was in hand all the while")
    equal(RTXViewModelMaterials.GetStats().materials, 2, "the bound on a session's materials counts from the return")
end

-- cl_rtx_material_fixer.lua: particle and effect materials without a texture, and the interface's solid colours.
function scenarios.particles()
    local scans = 0
    local texts = { ["materials/particle/smoke.vmt"] = '// a note\r\n"UnlitGeneric"\r\n{\r\n\t"$basetexture" "smoke"\r\n}',
        ["materials/particle/bare.vmt"] = '"Refract"\n{\n\t// "$basetexture" "gone"\n\t"$normalmap" "x"\n}',
        ["materials/particle/odd.vmt"] = 'include "x"\n$basetexture "y"', ["materials/particle/warp4_warp.vmt"] = '"Refract"\n{\n}' }
    file.Find = function(pattern)
        scans = scans + 1
        if pattern == "materials/particle/*.vmt" then return { "smoke.vmt", "bare.vmt", "odd.vmt", "warp4_warp.vmt" }, {} end
        return {}, {}
    end
    file.Read = function(path, where) return where == "GAME" and texts[path] or nil end
    local bare = newMaterial("particle/bare", {})
    newMaterial("particle/warp4_warp", {})
    newMaterial("particle/odd", { ["$basetexture"] = "odd" })
    load(2)()
    hook.Run("InitPostEntity")
    local function fixed() return bare.set["$basetexture"] == "file of debug/particleerror" end
    local function white() return Material("vgui/white").set["$basetexture"] == "file of rtx/guiwhite" end
    check(fixed() and white(), "the start")
    check(not opened["particle/smoke"] and opened["particle/odd"], "a material is opened, and its texture loaded, to learn what its file says")
    check(next(Material("particle/odd").set) == nil and next(Material("particle/warp4_warp").set) == nil, "a material that must not be touched")
    local first = scans
    toSource()
    check(next(bare.set) == nil and next(Material("vgui/white").set) == nil, "Source draws them as they were made")
    toTracing()
    check(fixed() and white(), "the return")
    equal(scans, first, "the return scans the folders")
    -- A map that starts in Source is left alone, whatever is typed, and gets its fixes on the first return only.
    newMap(true)
    scans, bare = 0, newMaterial("particle/bare", {})
    local typed = {}
    concommand.Add = function(name, fn) typed[name] = fn end
    load(2)()
    hook.Run("InitPostEntity")
    typed.rtx_fixmaterials_fixnow() typed.rtx_fixgui_fixnow()
    check(scans == 0 and next(bare.set) == nil and next(Material("vgui/white").set) == nil, "a map started in Source")
    toTracing()
    check(fixed() and white() and scans == first, "its first return")
    toSource() toTracing()
    check(fixed() and white() and scans == first, "its second return")
end

-- lua/entities/gmod_lamp.lua and gmod_light.lua: Sandbox's lamp and light, whose light is path traced. The stand-in for
-- Sandbox's own files is made here; the RTX fixes read them for Source alone.
local function sandbox()
    local read = {}
    baseclass = { DrawTranslucent = function(self, flags) self:Draw(flags) end }
    function AccessorFunc(tab, var, name) tab["Set" .. name] = function(self, v) self[var] = v end tab["Get" .. name] = function(self) return self[var] end end
    function Model(path) return path end
    MATERIAL_LIGHT_SPOT, MATERIAL_LIGHT_POINT = 2, 1
    function include(path)
        read[#read + 1] = path
        function ENT:DrawEffects() self.glows = (self.glows or 0) + 1 end
        function ENT:GetLightInfo() return { Offset = Vector(9, 0, 4), Angle = Angle(90, 0, 0), NearZ = 6 } end
    end
    return read
end
local function entity(class, methods)
    local e = { on = true, class = class, draws = {}, texture = "" }
    for name, value in pairs({ GetOn = function(self) return self.on end, IsDormant = function(self) return self.dormant == true end,
        GetNoDraw = function() return false end, GetClass = function(self) return self.class end,
        DrawModel = function(self, flags) self.draws[#self.draws + 1] = tostring(flags) end,
        GetColor = function() return Color(255, 128, 0) end, GetBrightness = function() return 20 end,
        GetDistance = function() return 5000 end, GetLightFOV = function() return 300 end, GetLightSize = function() return 256 end,
        GetPos = function() return Vector(100, 0, 0) end, GetAngles = function() return Angle() end,
        LocalToWorld = function(_, v) return Vector(100, 0, 0) + v end, LocalToWorldAngles = function(_, a) return a end,
        GetChildren = function(self) return self.children or {} end, GetNW2String = function(self) return self.texture end,
        SetNW2String = function(self, _, v) self.texture = v end }) do e[name] = value end
    for name, value in pairs(methods) do if type(value) == "function" then e[name] = value end end
    return e
end
function scenarios.lamps()
    local read = sandbox()
    local lit, single = {}, false
    game = { SinglePlayer = function() return single end }
    local function projector(kind)
        return function()
            local light = { kind = kind, updates = 0 }
            for _, name in ipairs({ "EnableShadows", "Texture", "Pos", "Angles", "NearZ", "FarZ", "FOV", "Color", "Brightness" }) do
                light["Set" .. name] = function(self, v) self[name] = v end
            end
            function light:Update() self.updates = self.updates + 1 end
            function light:Remove() self.valid = false end
            lit[#lit + 1] = light
            return light
        end
    end
    ProjectedTexture = projector("wrapped")
    RTXProjectedTextureWrapper = { Original = projector("the game's") }
    local world = {}
    ents = { FindByClass = function(class) equal(class, "gmod_lamp", "looked for") return world end }
    local states = {}
    render = setmetatable({ SuppressEngineLighting = function(on) states[#states + 1] = tostring(on) end,
        SetLocalModelLights = function() states[#states + 1] = "light" end }, { __index = function() return noop end })
    ENT = {}
    load(2)()
    local class = ENT
    ENT = nil
    local lamp = entity("gmod_lamp", class)
    world[1] = lamp
    local function shining() local n = 0 for _, light in ipairs(lit) do if light.valid ~= false then n = n + 1 end end return n end
    hook.Run("Think")
    lamp:Draw(1) lamp:DrawTranslucent(1)
    equal(table.concat(states, " "), "true light false true light false", "how path tracing draws a lamp")
    equal(#read + #lit, 0, "path tracing reads Sandbox's file or projects a light")
    check(not attached("Think", "RTXLampsInSource"), "path tracing works for the lamps each frame")
    toSource()
    states = {}
    lamp:Draw(1) lamp:DrawTranslucent(1)
    equal(#states, 0, "Source draws the lamp with path tracing's lighting")
    equal(lamp.glows, 1, "Source without the lamp's glow")
    hook.Run("Think") hook.Run("Think")
    equal(shining(), 1, "the lamp's light in Source")
    local light = lit[1]
    equal(light.kind, "the game's", "the light also became a Remix light")
    check(light.updates == 2 and light.EnableShadows == true, "the light is not kept up to date")
    check(light.Pos.x == 104 and light.Pos.z == 4 and light.Angles.p == 90 and light.NearZ == 6, "the light is not where Sandbox has it")
    check(light.FarZ == 2048 and light.Brightness == 8 and light.FOV == 170, "another player's lamp beyond Sandbox's limits")
    equal(light.Texture, "effects/flashlight001", "the light's texture")
    single, lamp.texture = true, "effects/other" hook.Run("Think")
    check(light.FarZ == 5000 and light.Brightness == 20 and light.Texture == "effects/other", "single player's lamp")
    lamp.on = false hook.Run("Think") equal(shining(), 0, "a lamp that is off")
    lamp.on = true hook.Run("Think") equal(shining(), 1, "a lamp switched on in Source")
    lamp.dormant = true hook.Run("Think") equal(shining(), 0, "a lamp out of reach")
    lamp.dormant = nil hook.Run("Think")
    toTracing()
    equal(shining(), 0, "the light stays after the return")
    check(not attached("Think", "RTXLampsInSource"), "path tracing works for the lamps after the return")
    toSource() hook.Run("Think") equal(shining(), 1, "a second visit")
    lamp.valid, world = false, {} hook.Run("Think") equal(shining(), 0, "the light of a lamp that was removed")
    -- A lamp whose server has projected the light itself.
    world = { entity("gmod_lamp", class) }
    world[1].children = { { GetClass = function() return "env_projectedtexture" end } }
    hook.Run("Think") equal(shining(), 0, "a second light beside the server's own")
    equal(#read, 1, "Sandbox's file is read once")
    -- The server's part tells the clients the lamp's texture.
    CLIENT, SERVER, ENT = false, true, {}
    load(2)()
    local made = entity("gmod_lamp", ENT)
    made:SetFlashlightTexture("effects/chosen")
    check(made:GetFlashlightTexture() == "effects/chosen" and made.texture == "effects/chosen", "the texture stays on the server")
end
-- Every light that Lua makes with ProjectedTexture, the MMD flashlight among them.
function scenarios.projected()
    local Light = {}
    Light.__index = Light
    function Light:Update(...) self.updates = self.updates + 1 self.last = select("#", ...) return self end
    function FindMetaTable(name) return name == "ProjectedTexture" and Light or nil end
    function ProjectedTexture() return setmetatable({ updates = 0 }, Light) end
    -- An update while the game's shadows are off counts for nothing, and for nothing in path tracing.
    local shadows, task = false, nil
    function GetConVar(name) return name == "r_shadows" and { GetBool = function() return shadows end } or nil end
    timer = { Create = function(id, _, left, fn) task = { id = id, left = left, fn = fn } end,
        Remove = function(id) if task and task.id == id then task = nil end end }
    local function tenths(count)
        for _ = 1, count do
            local now = task
            if now then
                now.left = now.left - 1
                now.fn()
                if task == now and now.left == 0 then task = nil end
            end
        end
    end
    function CreateClientConVar(_, default) return { GetBool = function() return default == "1" end, GetFloat = function() return tonumber(default) end } end
    concommand, RemixLight = { Add = noop }, nil
    load(2)()
    local through, own = ProjectedTexture(), RTXProjectedTextureWrapper.Original()
    local new, gone = ProjectedTexture(), ProjectedTexture()
    equal(through:Update(), through, "what an update returns")
    own:Update() gone:Update()
    gone.valid = false
    hook.Run("NativeLoaderShaderChanged", false) tenths(20)
    check(through.updates == 1 and own.updates == 1, "a light is made again for path tracing")
    hook.Run("NativeLoaderShaderChanged", true) tenths(6)
    equal(through.updates, 1, "an update before the game's shadows are on")
    shadows = true
    tenths(1)
    equal(through.updates, 1, "an update in the very frame that turns the shadows on")
    tenths(1)
    check(through.updates == 2 and own.updates == 2, "a light stays dark in Source until its add-on updates it")
    check(new.updates == 0, "a light shines before its add-on has set it up")
    equal(gone.updates, 1, "a light that was removed")
    tenths(20)
    check(through.updates == 2 and not task, "more than one update a visit")
    hook.Run("NativeLoaderShaderChanged", false) shadows = false tenths(5)
    hook.Run("NativeLoaderShaderChanged", true) tenths(3) hook.Run("NativeLoaderShaderChanged", false) shadows = true tenths(20)
    equal(through.updates, 2, "an update after a visit that ended at once")
    hook.Run("NativeLoaderShaderChanged", true) tenths(20)
    equal(through.updates, 3, "a second visit")
    -- Somebody keeps the game's shadows off.
    shadows = false
    hook.Run("NativeLoaderShaderChanged", false) hook.Run("NativeLoaderShaderChanged", true) tenths(200)
    check(through.updates == 3 and not task, "waits for ever")
end
function scenarios.lights()
    local read = sandbox()
    local states, world = {}, {}
    ents = { FindByClass = function() return world end }
    render = setmetatable({ SuppressEngineLighting = function(on) states[#states + 1] = tostring(on) end,
        SetLocalModelLights = function() states[#states + 1] = "light" end }, { __index = function() return noop end })
    ENT = {}
    load(2)()
    local class = ENT
    ENT = nil
    local light, off = entity("gmod_light", class), entity("gmod_light", class)
    light.PixVis, off.PixVis, off.dormant = {}, {}, true
    world = { light, off }
    local function frame() hook.Run("PostDrawTranslucentRenderables", false, false, false) end
    light:Draw(1) frame()
    equal(table.concat(states, " "), "true light false", "how path tracing draws a light")
    check(#read == 0 and not light.glows, "path tracing reads Sandbox's file or draws the glow")
    toSource()
    states = {}
    light:Draw(1) frame()
    hook.Run("PostDrawTranslucentRenderables", false, true, false) hook.Run("PostDrawTranslucentRenderables", true, false, false)
    check(#states == 0 and light.glows == 1 and not off.glows, "Source's light without its glow, or drawn as for path tracing")
    toTracing() frame()
    check(light.glows == 1 and not attached("PostDrawTranslucentRenderables", "RTXLightsInSource"), "the glow after the return")
    toSource() frame()
    check(light.glows == 2 and #read == 1, "a second visit")
end

-- The custom renderers ("Performance Mode"): customrender/render_core.lua, the preset of autorun/cl_rtx.lua, the progress
-- box (cl_build_progress.lua). Their meshes have no light of Source's, and Source draws the map itself.
function scenarios.renderers()
    local steps, drew, frame = 0, 0, 1
    bit = require("bit")
    function FrameNumber() return frame end
    function EyePos() return Vector() end
    render = setmetatable({ GetRenderTarget = noop }, { __index = function() return noop end })
    local core
    local function start()
        load(2)()
        core = RemixRenderCore
        core.Register("PreDrawOpaqueRenderables", "a renderer", function() drew = drew + 1 end)
        core.ScheduleJob("a mesh", function() steps = steps + 1 end)
        -- The preset, as the client's autorun has it.
        local text = assert(io.open(arg[3], "rb")):read("*a"):gsub("\r\n", "\n")
        local from, to = text:find("local cv_custom_render", 1, true), text:find("local function LoadSubAddons", 1, true)
        assert(loadstring(text:sub(from, to - 1), "=cl_rtx.lua"))()
    end
    local function draw() frame = frame + 1 hook.Run("PreDrawOpaqueRenderables") hook.Run("PostDrawOpaqueRenderables") end
    vars.r_drawstaticprops, vars.r_DrawDisp, vars.r_DrawDetailProps, vars.rtx_custom_render = "1", "1", "1", "1"
    vars.cl_detaildist = "2048"
    start()
    core.SetWorldRendererReady(true)
    local function engine() return vars.r_drawstaticprops .. vars.r_DrawDisp .. vars.r_DrawDetailProps end
    draw()
    check(drew == 1 and steps == 1, "path tracing without the custom renderers")
    equal(engine() .. vars.rtx_patch_skip_world_draw, "0001", "the engine draws the map beside them")
    toSource() draw() draw()
    equal(drew, 1, "Source draws the custom meshes")
    equal(steps, 1, "Source builds a mesh, for its own shaders' vertices")
    equal(engine() .. vars.rtx_patch_skip_world_draw, "1110", "Source without the map's props, displacements or grass")
    core.SetWorldRendererReady(true)
    equal(vars.rtx_patch_skip_world_draw, "0", "a mesh set that gets ready in Source hides the world")
    core.Register("PostDrawTranslucentRenderables", "a late renderer", function() drew = drew + 1 end)
    core.Register("PreDrawTranslucentRenderables", "another", function() drew = drew + 1 end)
    hook.Run("PreDrawTranslucentRenderables")
    equal(drew, 1, "a renderer that registers in Source draws there")
    toTracing() draw()
    check(drew == 2 and steps == 2, "the custom renderers after the return")
    hook.Run("PreDrawTranslucentRenderables")
    equal(drew, 3, "the renderer that registered in Source")
    equal(engine() .. vars.rtx_patch_skip_world_draw, "0001", "the preset after the return")
    -- Switched off, and on again, in Source: only the return acts on it.
    toSource() commands = {} setvar("rtx_custom_render", "0")
    check(engine() == "111" and #commands == 0, "the setting changes Source")
    toTracing()
    equal(engine() .. vars.rtx_patch_skip_world_draw .. vars.rtx_mwr_enable, "11100", "switched off in Source")
    commands = {}
    toSource() toTracing()
    equal(table.concat(commands, ","), "rtx_patch_skip_world_draw 0,rtx_patch_skip_world_draw 0", "without the custom renderers nothing else is set")
    toSource() setvar("rtx_custom_render", "1")
    equal(engine(), "111", "the setting hides Source's props")
    toTracing()
    equal(engine() .. vars.rtx_mwr_enable, "0001", "switched on in Source")
    -- A map that starts in Source, in the game's own order: both files have loaded before anything says so, a command waits
    -- for the next frame, and the event comes three seconds into the map.
    newMap()
    RemixRenderCore, callbacks, drew, steps = nil, {}, 0, 0
    local waiting = {}
    function RunConsoleCommand(name, value) waiting[#waiting + 1] = { name, tostring(value) } end
    local function commandsRun() for _, command in ipairs(waiting) do setvar(command[1], command[2]) end waiting = {} end
    start()
    NativeLoaderRasterActive = true -- autorun/client/nativeloader_renderer.lua
    hook.Run("Initialize") commandsRun()
    hook.Run("InitPostEntity") commandsRun()
    for _ = 1, 160 do draw() pass(1 / 60) end
    check(drew == 0 and steps == 0, "a map started in Source draws or builds the custom meshes: " .. drew .. ", " .. steps)
    equal(engine(), "111", "a map started in Source has no props, displacements or grass")
    toSource() commandsRun() draw()
    check(drew == 0 and engine() == "111", "the event on such a map")
    toTracing() commandsRun() draw()
    check(drew == 1 and steps == 1 and engine() == "000", "its first return")
end

-- The part of cl_rtx.lua for a map's grass: path tracing keeps the distance it had, Source has the game's own.
function scenarios.grass()
    local text = assert(io.open(arg[2], "rb")):read("*a"):gsub("\r\n", "\n")
    local from, to = text:find("local GRASS = 2048", 1, true), text:find("local function LoadSubAddons", 1, true)
    local part = assert(loadstring(text:sub(from, to - 1), "=cl_rtx.lua"))
    -- The game sets the distance at every map start: its own, or the map's if that is less.
    local function start(distance, source)
        hooks, timers, commands, NativeLoaderRasterActive = {}, {}, {}, source
        part()
        vars.cl_detaildist = distance
        hook.Run("InitPostEntity") pass(0)
    end
    start("3072.000000")
    equal(vars.cl_detaildist, "2048", "path tracing with more grass than before")
    for _ = 1, 2 do
        toSource() equal(vars.cl_detaildist, "3072", "Source with less grass than the game's own")
        toTracing() equal(vars.cl_detaildist, "2048", "the return")
    end
    for _, typed in ipairs({ "500", "5000" }) do
        start("3072.000000")
        vars.cl_detaildist = typed
        toSource() equal(vars.cl_detaildist, typed, "the player's own choice")
        toTracing() equal(vars.cl_detaildist, typed, "the player's own choice after the return")
    end
    start("1200.000000")
    toSource() toTracing()
    check(vars.cl_detaildist == "1200.000000" and #commands == 0, "a map that asks for less")
    start("3072.000000", true)
    equal(vars.cl_detaildist, "3072.000000", "a map started in Source")
    toTracing() equal(vars.cl_detaildist, "2048", "its first return")
end
function scenarios.progress()
    local made, closed = 0, 0
    NativeLoaderRasterActive = nil
    RemixRenderCore = { _worldBuildState = { active = true, processed = 1, total = 10 } }
    vgui = { Register = noop, Create = function() made = made + 1 return { Remove = function(self) self.valid = false closed = closed + 1 end,
        Close = noop } end }
    local clock = 0
    SysTime = function() return clock end
    local function frame() clock = clock + 0.2 hook.Run("Think") end
    load(2)()
    pass(1.1) frame() frame()
    equal(made, 1, "the box while meshes are built")
    toSource() frame() frame()
    equal(closed, 1, "the box waits in front of Source for meshes that are not built there")
    toTracing() frame()
    equal(made, 2, "the box with the rest of the work")
end

assert(scenarios[scenario], "no such scenario")()
say("PASS " .. scenario)
