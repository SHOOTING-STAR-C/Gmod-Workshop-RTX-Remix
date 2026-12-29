-- The RTX fixes' material pipeline and the entities that appear while a map runs (cl_material_pipeline.lua): a fixer costs
-- a fifth of a millisecond on a clock of its own.
-- usage: luajit material_pipeline_harness.lua <cl_material_pipeline.lua>
local function check(ok, why) if not ok then error("FAIL " .. why, 2) end end
local clock, timers, hooks, fixed, order, idle = 0, {}, {}, {}, {}, false
CLIENT = true
jit = {arch = "x64"}
function SysTime() return clock end
function Color() return {} end
function MsgC() end
function print() end
function IsValid(v) return type(v) == "table" and v.valid ~= false end
function LocalPlayer() end
function CreateClientConVar() end
function GetConVar(name) return {GetBool = function() return name == "rtx_mat_enabled" end} end
concommand = {Add = function() end}
hook = {Add = function(event, id, fn) hooks[event .. "/" .. id] = fn end, Remove = function(event, id) hooks[event .. "/" .. id] = nil end}
timer = {Simple = function(delay, fn) timers[#timers + 1] = {at = clock + delay, fn = fn} end}
ents = {GetAll = function() return {} end}
game = {GetWorld = function() end}
table.Count = function(t) local n = 0 for _ in pairs(t) do n = n + 1 end return n end
local off = {IsEnabled = function() return false end}
RTXFixPBR, RTXFixRefract, RTXRemoveDetail = off, off, off
-- Materials as the engine keeps them; every other name is a plain one.
local materials = {}
local function texture(missing) return {IsError = function() return missing end} end
local function material(name, flags, hasBase, missing)
    local m = {envmap = "cube", recomputed = 0}
    function m:IsError() return missing == true end
    function m:GetInt(key) return key == "$flags" and flags or nil end
    function m:GetTexture(key) return texture(key ~= "$basetexture" or not hasBase) end
    function m:SetUndefined(key) if key == "$envmap" then self.envmap = nil end end
    function m:Recompute() self.recomputed = self.recomputed + 1 end
    materials[name] = m
    return m
end
function Material(name) return materials[name] or material(name, 0, true) end
RTXFixSolidColor = {IsEnabled = function() return true end, ProcessMaterial = function(name)
    if not idle then idle = true clock = clock + .015 end
    fixed[name] = (fixed[name] or 0) + 1 order[#order + 1] = name clock = clock + .0002
end}
local cleared = {}
function RTXFixSolidColor.ClearCache(sameFiles) cleared[#cleared + 1] = tostring(sameFiles) end
assert(loadfile(arg[1]))()

-- One frame: the timers that are due, and what they cost.
local longest = 0
local function frame()
    local due, rest = {}, {}
    for _, t in ipairs(timers) do if t.at <= clock then due[#due + 1] = t.fn else rest[#rest + 1] = t end end
    timers = rest
    local before = clock
    for _, fn in ipairs(due) do fn() end
    check(clock == before, "work in the middle of a frame")
    -- The first question to the game at a frame's end waits for its render thread, as the game itself would do next.
    idle = false
    if hooks["PostRender/RTXMaterialPipeline_NewEntity"] then hooks["PostRender/RTXMaterialPipeline_NewEntity"]() end
    local cost = clock - before - (idle and .015 or 0)
    longest = math.max(longest, cost)
    clock = clock + .016
    return cost
end
for _ = 1, 40 do frame() end -- the pipeline starts half a second after the player is in
hooks["InitPostEntity/RTXMaterialPipeline_Init"]()
for _ = 1, 40 do frame() end
local appear = hooks["OnEntityCreated/RTXMaterialPipeline_NewEntity"]
local function entity(names, over)
    return {GetMaterials = function() return names end, GetSubMaterial = function(_, i) return over and over[i] or "" end}
end
local function run() local frames, quiet = 0, 0 while #timers > 0 or quiet < 2 do if frame() > 0 then frames, quiet = frames + 1, 0 else quiet = quiet + 1 end check(clock < 100, "it never ends") end return frames end

-- A prop: all of it in the frame in which it was done before.
appear(entity({"a", "b", "c"}))
local frames = run()
check(frames == 1 and fixed.a == 1 and fixed.b == 1 and fixed.c == 1, "a prop's materials in one frame: " .. frames)
-- A character of a hundred materials, and one of its kind in the middle of it.
local many = {} for i = 1, 100 do many[i] = "mmd/x/" .. i end
order, longest = {}, 0
appear(entity(many, {[3] = "over"}))
for _ = 1, 9 do frame() end
appear(entity(many))
run()
check(longest < .0013, "a frame of " .. longest * 1000 .. " ms")
check(#order == 101 and fixed.over == 1, #order .. " materials")
for i = 1, 100 do check(fixed["mmd/x/" .. i] == 1, "material " .. i .. " was done " .. tostring(fixed["mmd/x/" .. i]) .. " times") end
-- One that goes before its turn asks for nothing, and what was done is not done again.
local gone = entity({"d"}) appear(gone) gone.valid = false run() check(not fixed.d, "an entity that is gone")
appear(entity(many)) check(run() == 0, "done again")
-- After a map's clean-up everything is new, as before.
hooks["PostCleanupMap/RTXMaterialPipeline_Reinit"]() run()
appear(entity({"a"})) run() check(fixed.a == 2, "after a clean-up")
-- Enter Source with a partly processed batch, one waiting entity and another with a timer still running.
local renderer = hooks["NativeLoaderRendererChanged/RTXMaterialPipeline_Refresh"]
local partial = {}
for i = 1, 30 do partial[i] = "old/" .. i end
order = {}
appear(entity(partial))
for _ = 1, 9 do frame() end
check(#order > 0 and #order < #partial, "expected a partial batch")
local retained = setmetatable({}, {__mode = "v"})
local function transient(name)
    local ent = entity({name})
    retained[name] = ent
    appear(ent)
end
transient("queued")
transient("delayed")
table.remove(timers, 1).fn()
NativeLoaderRasterActive = true
renderer(false)
order = {}
for i = 1, 100 do transient("source/" .. i) end
check(#timers == 1, "scheduled entity work in Source")
run()
collectgarbage("collect")
check(next(retained) == nil, "retained entities after switching to Source")
check(#order == 0, "fixed materials in Source")
-- Recollect only the entities now on the map, including their overrides. Resume ordinary spawns too.
ents.GetAll = function() return {entity({"a", "current"}, {[2] = "currentOver"})} end
NativeLoaderRasterActive = false
renderer(true)
hooks["Think/RTXMaterialPipeline_ProcessQueue"]()
run()
check(#order == 3 and fixed.a == 3 and fixed.current == 1 and fixed.currentOver == 1, "stale or missing materials on return")
appear(entity({"new"}))
run()
check(fixed.new == 1, "new entities stopped after return")
-- A change of renderer makes the materials anew and leaves the texture files alone. The player's command clears all.
RTXMaterialPipeline.ClearCache()
check(table.concat(cleared, " ") == "true true nil", "what the fixers are told to forget: " .. table.concat(cleared, " "))
-- A material with $multipass (0x200) is drawn a second time for its reflection: not while tracing. One without that flag,
-- one that is nothing but its reflection and one that the game does not have stay as they are.
local guard, plain = material("guard", 0x240, true), material("plain", 0x40, true)
local chrome, gone = material("chrome", 0x200, false), material("gone", 0x200, true, true)
local all = entity({"guard", "plain", "chrome", "gone"})
appear(all)
run()
check(guard.envmap == nil and guard.recomputed == 1, "the reflection's own pass stays")
check(plain.envmap and chrome.envmap and gone.envmap and plain.recomputed + chrome.recomputed + gone.recomputed == 0,
    "another material lost its reflection")
-- The reload of a switch brings it back for Source, and the return takes it off again.
NativeLoaderRasterActive = true
renderer(false)
guard.envmap = "cube"
appear(all)
run()
check(guard.envmap == "cube", "Source without the reflection")
ents.GetAll = function() return {all} end
NativeLoaderRasterActive = false
renderer(true)
hooks["Think/RTXMaterialPipeline_ProcessQueue"]()
run()
check(guard.envmap == nil and guard.recomputed == 2, "the reflection's own pass after the return")
io.write("PASS\n")
