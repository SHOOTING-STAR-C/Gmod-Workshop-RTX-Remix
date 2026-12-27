-- Drive the production controller with a queued renderer. Only present() can acknowledge a request.
local script, scenario = arg[1], arg[2]
local now, frame, started = 0, 0, false
local active, requested, calls, syncs = false, false, 0, 0
local hooks, commands, callbacks, variables, events, pending = {}, {}, {}, {}, {}, {}
local poster

local function variable(key, value, engine)
    local cv = { value = value }
    variables[key] = cv
    function cv:GetString() return self.value end
    function cv:GetBool() return self.value == "1" end
    function cv:SetString(s)
        assert(not engine, "console command required")
        self.value = s
        if callbacks[key] then callbacks[key]() end
    end
    function cv:SetBool(b) self:SetString(b and "1" or "0") end
    return cv
end
function CreateClientConVar(key, default, save, userinfo)
    assert(key == "nativeloader_rtx" and default == "1" and not save and not userinfo)
    return variable(key, default)
end
function GetConVar(key) return variables[key] end
function RealTime() return now end
function CurTime() return now end
function FrameNumber() return frame end
function NativeLoaderRTXStart() return scenario ~= "vanilla" end
function RTX_SyncPatches() syncs = syncs + 1 end
function RunConsoleCommand(key, value)
    assert(variables[key] and type(value) == "string", key)
    pending[#pending + 1] = { key, value }
end
hook = {
    Add = function(name, _, fn) hooks[name] = fn end,
    Run = function(name, traced)
        assert(name == "NativeLoaderRendererChanged" and traced ~= NativeLoaderRasterActive)
        events[#events + 1] = traced and "rtx" or "source"
    end
}
cvars = { AddChangeCallback = function(name, fn) callbacks[name] = fn end }
concommand = { Add = function(name, fn) commands[name] = fn end }
nlengineguard = {
    PosterStatus = function() if poster then return { state = poster } end end,
    RasterV1 = function(target, leaving)
        if target ~= nil then
            assert(started and type(target) == "boolean")
            calls, requested = calls + 1, target and not leaving
        end
        return active, requested, 0, 0, "", "", scenario == "map"
    end
}
if scenario == "old" then nlengineguard.RasterV1 = nil end
local originals = {
    r_3dsky = "0", r_shadows = "0", r_novis = "1", r_radiosity = "2", r_lightinterp = "0",
    rtx_show_3dsky_warning = "1", rtx_patch_vis_pas = "1", rtx_patch_forcenovis = "0",
    rtx_patch_frustumcull_engine = "1", rtx_patch_cullnode = "0",
    mat_dxlevel = "90", mat_antialias = "0", r_forcehwlight = "0", sv_cheats = "0"
}
if scenario == "own" then
    originals.r_3dsky, originals.r_shadows, originals.r_novis = "1", "1", "0"
    originals.rtx_show_3dsky_warning = "0"
end
for k, v in pairs(originals) do variable(k, v, k:sub(1, 4) ~= "rtx_") end
dofile(script)
if scenario == "old" or scenario == "vanilla" then
    assert(not next(hooks) and not next(commands) and not NativeLoaderRenderer and calls == 0)
    print("PASS " .. scenario)
    return
end
assert(NativeLoaderRenderer.status == nlengineguard.RasterV1)
local switch = commands.nativeloader_rtx_toggle
local function present()
    active = requested
    frame = frame + 1
    for _, item in ipairs(pending) do
        local key, s = item[1], item[2]
        if key == "r_3dsky" and s == "1" then assert(not GetConVar("rtx_show_3dsky_warning"):GetBool()) end
        variables[key].value = s
    end
    pending = {}
end
local function step(count, frozen)
    for _ = 1, count do
        now = now + 0.05
        if not frozen then present() end
        hooks.Think()
    end
end
local function checkOriginals()
    for k, v in pairs(originals) do assert(variables[k].value == v, k .. " should be " .. v) end
    assert(not NativeLoaderRasterActive and not active and not requested)
end
step(40)
assert(calls == 0)
started = true
hooks.InitPostEntity()
step(41)
assert(calls == 0)
step(19)

if scenario == "busy" then
    poster = "starting"
    switch()
    step(23)
    assert(calls == 0)
    poster = "rendering"
    step(10)
    assert(calls == 0)
    poster = nil
    step(22)
    assert(active and NativeLoaderRasterActive)
    switch()
    step(13)
    NLVR = {}
    switch()
    step(18)
    assert(GetConVar("nativeloader_rtx"):GetBool())
    checkOriginals()
elseif scenario == "rapid" then
    switch()
    switch()
    step(20)
    assert(calls == 0)
    switch()
    step(8)
    assert(active and NativeLoaderRasterActive and not GetConVar("r_shadows"):GetBool())
    switch()
    step(40)
    assert(table.concat(events, ",") == "source,rtx")
    checkOriginals()
elseif scenario == "shutdown" then
    switch()
    step(8)
    assert(NativeLoaderRasterActive)
    hooks.ShutDown()
    step(40)
    assert(#events == 1)
    checkOriginals()
elseif scenario == "queued" then
    switch()
    step(25, true)
    assert(requested and calls == 1 and not active and not NativeLoaderRasterActive and syncs == 0)
    switch()
    step(10, true)
    assert(calls == 2)
    step(10)
    assert(#events == 0)
    checkOriginals()
else
    if scenario ~= "map" then
        checkOriginals()
        assert(calls == 0)
        switch()
    end
    step(8)
    assert(active and NativeLoaderRasterActive and variables.r_3dsky:GetBool())
    assert(variables.r_radiosity.value == "4" and variables.r_novis.value == "0")
    assert(variables.rtx_patch_frustumcull_engine.value == "0")
    assert(variables.rtx_show_3dsky_warning.value == originals.rtx_show_3dsky_warning)
    if scenario ~= "map" then
        step(24, true)
        assert(variables.r_shadows.value == originals.r_shadows)
    end
    step(26)
    assert(variables.r_shadows:GetBool())
    NativeLoaderRenderer.toggle()
    step(24)
    assert(calls == 2 and syncs == 2 and table.concat(events, ",") == "source,rtx")
    checkOriginals()
end
print("PASS " .. scenario)
