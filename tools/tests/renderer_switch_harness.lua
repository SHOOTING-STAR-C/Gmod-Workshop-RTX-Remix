-- Drive the production controller with a queued renderer. Only present() can acknowledge a request.
local script, scenario = arg[1], arg[2]
local now, frame, started = 0, 0, false
local active, requested, calls, syncs = false, false, 0, 0
local hooks, commands, callbacks, variables, events, pending = {}, {}, {}, {}, {}, {}
local poster
local agencyCase = scenario:match("^agency") ~= nil
local tagsCase = scenario:match("^tags") ~= nil
local profiles = scenario == "profiles" or scenario == "launch"
local hasShaders = profiles or agencyCase or tagsCase or scenario == "sm3" or scenario == "reversed" or scenario == "reenter" or
    scenario == "turnaround" or scenario == "timings" or scenario == "dx9" or scenario == "leaving"
local source, submitted, selected = false, false, {}
local observed = scenario ~= "dx9"
local presentationPeriod, shaderPeriod, awaitingReturn = 1, 1, false

local function variable(key, value, engine)
    local cv = { value = value }
    variables[key] = cv
    function cv:GetString() return self.value end
    function cv:GetInt() return tonumber(self.value) end
    function cv:SetInt(n) self:SetString(tostring(n)) end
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
    if profiles and key:find("^nativeloader_source_") then
        assert(default == "0" and save and not userinfo)
    else
        assert(key == "nativeloader_rtx" and default == "1" and not save and not userinfo)
    end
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
    if key == "mat_antialias" or key == "mat_aaquality" then assert(value == "0", "automatic MSAA enable") end
    pending[#pending + 1] = { key, value }
end
hook = {
    Add = function(name, _, fn) hooks[name] = fn end,
    Run = function(name, traced)
        if name == "NativeLoaderShaderChanged" then
            assert(hasShaders and source == traced and active)
            selected[#selected+1] = traced and "sm3" or "fixed"
            return
        end
        assert(name == "NativeLoaderRendererChanged" and traced ~= NativeLoaderRasterActive)
        if traced then awaitingReturn = true end
        events[#events + 1] = traced and "rtx" or "source"
    end
}
cvars = { AddChangeCallback = function(name, fn) callbacks[name] = fn end }
concommand = { Add = function(name, fn) commands[name] = fn end }
nlengineguard = {
    PosterStatus = function() if poster then return { state = poster } end end,
    RasterV1 = function(target, leaving)
        if target ~= nil then
            assert((started or scenario == "launch" and target) and type(target) == "boolean")
            calls, requested = calls + 1, target and not leaving
        end
        return active, requested, 0, 0, "", "", scenario == "map" or scenario == "launch"
    end
}
local profile, options
if profiles then
    options = { ready = true, upscaler = 1, frame_generation = 1 }
    RemixConfig = { GetUpscalingState = function() return options end }
    nlengineguard.SourceProfileV1 = function(up, level, fg)
        profile = 100 * up + 10 * level + fg
        return true
    end
end
if hasShaders then
    nlengineguard.SourceShadersV1 = function(want)
        if want then assert(active and requested and NativeLoaderRasterActive) end
        if want ~= nil then submitted = want end
        return source, source and observed
    end
end
if scenario == "old" then nlengineguard.RasterV1 = nil end
local originals = {
    r_3dsky = "0", r_shadows = "0", r_novis = "1", r_radiosity = "2", r_lightinterp = "0",
    rtx_show_3dsky_warning = "1", rtx_patch_vis_pas = "1", rtx_patch_forcenovis = "0",
    rtx_patch_frustumcull_engine = "1", rtx_patch_cullnode = "0",
    r_WaterDrawReflection = "0", r_WaterDrawRefraction = "0", r_waterforceexpensive = "0",
    mat_softwareskin = "1", mat_disable_bloom = "1", mat_bumpmap = "1", mat_fastnobump = "0",
    mat_specular = "1", r_unloadlightmaps = "0", mat_dxlevel = "90", mat_antialias = "0", r_forcehwlight = "0", sv_cheats = "0"
}
if scenario == "own" then
    originals.r_3dsky, originals.r_shadows, originals.r_novis = "1", "1", "0"
    originals.rtx_show_3dsky_warning = "0"
end
for k, v in pairs(originals) do variable(k, v, k:sub(1, 4) ~= "rtx_") end
if profiles then
    variable("r_drawmodeldecals", "0", true)
    variable("mat_aaquality", "0", true)
end
local remaster, initialStock
local tagCalls, syncCalls, timeLeft, messages = 0, 0, 12, 0
if agencyCase then
    game = { GetMap = function() return scenario == "agency-other" and "gm_construct" or "gm_csgoagency" end }
    if scenario == "agency-leave" then initialStock = false end
    if scenario == "agency-stock" then initialStock = true end
    remaster = {
        stock = initialStock,
        scopedSaved = {},
        RestoreEngineSettings = function() error("the remaster owns its saved settings") end,
        ApplyEngineSettings = function()
            if not remaster.stock and game.GetMap() == "gm_csgoagency" then
                variables.r_3dsky.value, variables.rtx_patch_vis_pas.value = "0", "1"
            end
        end,
    }
    AGRTX = remaster
    hook.GetTable = function() return { PreRender = { AGRTX_EngineSettings = remaster.ApplyEngineSettings } } end
elseif tagsCase then
    local level = scenario == "tags-flat" and "gm_flatgrass" or "gm_construct"
    game = { GetMap = function() return level end }
    if scenario == "tags-expired" then timeLeft = nil end
    if scenario == "tags-paused" then timeLeft = -12 end
    timer = {
        TimeLeft = function(id) assert(id == "CFRTX_Settings") return timeLeft end,
        Pause = function()
            assert(timeLeft > 0)
            timeLeft = -timeLeft
            if scenario ~= "tags" then return true end
        end,
        UnPause = function() assert(timeLeft < 0) timeLeft = -timeLeft return true end
    }
    function MsgN() messages = messages + 1 end
    remaster = {
        map = level, started = true, tagData = {}, scopedSaved = {},
        ApplyEngineSettings = function()
            if not remaster.stock and scenario ~= "tags-unrelated" then
                variables.r_3dsky.value, variables.rtx_patch_vis_pas.value = "0", "1"
            end
        end,
        RestoreEngineSettings = function() error("unwound the whole map") end,
        BindTags = function()
            tagCalls = tagCalls + 1
            assert(not source and active and requested and not remaster.stock)
            if scenario == "tags-error" then error("missing asset") end
        end,
        SyncTagCategories = function() syncCalls = syncCalls + 1 end
    }
    CFRTX = remaster
    local fn = remaster.ApplyEngineSettings
    if scenario == "tags-unrelated" then fn = function() end end
    hook.GetTable = function() return { PreRender = { CFRTX_EngineSettings = fn } } end
end
dofile(script)
if scenario == "old" or scenario == "vanilla" then
    assert(not next(hooks) and not next(commands) and not NativeLoaderRenderer and calls == 0)
    print("PASS " .. scenario)
    return
end
assert(NativeLoaderRenderer.status == nlengineguard.RasterV1)
local switch = commands.nativeloader_rtx_toggle
local function present()
    if frame % presentationPeriod == 0 then active = requested end
    if frame % shaderPeriod == 0 then source = submitted end
    if not active and not requested then awaitingReturn = false end
    assert(not (awaitingReturn and submitted), "requested SM3 before the return to RTX was presented")
    frame = frame + 1
    for _, item in ipairs(pending) do
        local key, s = item[1], item[2]
        if key == "r_3dsky" and s == "1" then assert(not GetConVar("rtx_show_3dsky_warning"):GetBool()) end
        variables[key].value = s
    end
    pending = {}
    if remaster then remaster.ApplyEngineSettings() end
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
    assert(not NativeLoaderRasterActive and not NativeLoaderDX9Active and not NativeLoaderSM3Active)
    assert(not active and not requested)
end
step(40)
assert(calls == (scenario == "launch" and 1 or 0))
started = true
hooks.InitPostEntity()
step(41)
assert(calls == (scenario == "launch" and 1 or 0))
step(19)

if profiles then
    assert(NativeLoaderRenderer.profiles and profile == 0)
    local aa, extra = variables.mat_antialias, variables.mat_aaquality
    local function setAA()
        aa.value, extra.value = "4", "2" -- the player, outside the Lua guard
        step(17)
    end
    if scenario ~= "launch" then
        setAA()
        assert(aa:GetInt() == 0 and extra:GetInt() == 0)
        switch()
    end
    step(30)
    assert(source and active and variables.r_drawmodeldecals:GetBool())
    setAA()
    assert(aa:GetInt() == 0 and extra:GetInt() == 0)
    variables.nativeloader_source_upscaler:SetInt(1)
    variables.nativeloader_source_frame_generation:SetInt(1)
    step(8)
    assert(profile == 101 and aa:GetInt() == 0, "no implicit MSAA restore")
    setAA()
    assert(aa:GetInt() == 4 and extra:GetInt() == 2)
    variables.nativeloader_source_upscaler:SetInt(3)
    variables.nativeloader_source_quality:SetInt(1)
    step(16)
    assert(profile == 311 and aa:GetInt() == 0 and extra:GetInt() == 0)
    assert(options.upscaler == 1 and options.frame_generation == 1, "RTX choices stay independent")
    commands.nativeloader_source_reset()
    step(8)
    assert(profile == 0 and aa:GetInt() == 0)
    options.upscaler, options.frame_generation = 0, 0
    setAA()
    assert(aa:GetInt() == 4)
    options.frame_generation = 2
    step(14)
    assert(aa:GetInt() == 0 and extra:GetInt() == 0)
    options.frame_generation = 0
    setAA()
    switch()
    step(40)
    checkOriginals()
    assert(not variables.r_drawmodeldecals:GetBool() and extra:GetInt() == 0)
elseif tagsCase then
    local original = timeLeft
    for i = 1, 2 do
        switch()
        step(32)
        assert(source and variables.r_3dsky:GetBool() and not variables.rtx_patch_vis_pas:GetBool())
        if scenario == "tags-unrelated" then
            assert(not remaster.stock and timeLeft == original)
        else
            assert(remaster.stock and (not timeLeft or timeLeft < 0))
        end
        if scenario == "tags-leave" then
            hooks.ShutDown()
            step(20)
            checkOriginals()
            assert(not remaster.stock and tagCalls == 0)
            break
        end
        switch()
        step(32)
        checkOriginals()
        assert(not remaster.stock and timeLeft == original)
        local expected = scenario == "tags-unrelated" and 0 or i
        assert(tagCalls == expected)
        assert(syncCalls == (scenario == "tags-error" and 0 or expected))
        assert(messages == (scenario == "tags-error" and i or 0))
    end
elseif agencyCase then
    assert(remaster.stock == initialStock)
    switch()
    step(32)
    assert(NativeLoaderSM3Active and variables.r_3dsky:GetBool() and not variables.rtx_patch_vis_pas:GetBool())
    if scenario == "agency-other" then
        assert(remaster.stock == nil)
    else
        assert(remaster.stock == true)
    end
    if scenario == "agency-replaced" then AGRTX = { stock = true } end
    if scenario == "agency-changed" then remaster.stock = false end
    if scenario == "agency-leave" then hooks.ShutDown() else switch() end
    step(32)
    checkOriginals()
    if scenario == "agency-replaced" then
        assert(AGRTX.stock and remaster.stock)
    elseif scenario == "agency-changed" then
        assert(remaster.stock == false)
    else
        assert(remaster.stock == initialStock)
    end
elseif scenario == "timings" then
    -- Move two reversals across the console, material and presentation acknowledgements.
    -- A few stalled frames exercise the case where only the clock advances.
    for period = 1, 7 do
        presentationPeriod, shaderPeriod = period, 1 + period % 3
        for first = 0, 25 do
            for second = 0, 23 do
                switch()
                step(first)
                switch()
                step(second)
                switch()
                step(second % 6, true)
                step(80)
                assert(active and requested and submitted and source and NativeLoaderSM3Active)
                assert(variables.r_3dsky:GetBool() and variables.r_shadows:GetBool())
                assert(variables.r_WaterDrawReflection:GetBool() and not variables.mat_softwareskin:GetBool())
                switch()
                step(45)
                checkOriginals()
                assert(not submitted and not source and not NativeLoaderSM3Active)
            end
        end
    end
elseif hasShaders then
    switch()
    for _ = 1, 20 do step(1) if NativeLoaderRasterActive then break end end
    assert(not submitted and NativeLoaderRasterActive)
    step(6, true)
    assert(not submitted, "material request before the frame that applies the water settings")
    for _ = 1, 20 do step(1) if submitted then break end end
    assert(submitted and not source and NativeLoaderRasterActive and not NativeLoaderSM3Active)
    step(30, true)
    assert(not source and not NativeLoaderSM3Active and not variables.r_shadows:GetBool())
    if scenario == "reversed" then
        switch()
        step(8, true)
        assert(not submitted and not source and #selected == 0)
        assert(active and requested and not NativeLoaderRasterActive, "tracing resumed before queued restores ran")
    else
        step(25)
        assert(NativeLoaderDX9Active and source and variables.r_shadows:GetBool())
        if scenario == "dx9" then
            assert(not NativeLoaderSM3Active, "the family alone does not prove a 3.0 draw")
            observed = true
            step(5)
            assert(#selected == 1, "the first SM3 draw cannot trigger another material reload")
        end
        assert(NativeLoaderSM3Active)
        assert(variables.r_WaterDrawReflection:GetBool() and variables.r_WaterDrawRefraction:GetBool())
        assert(not variables.mat_softwareskin:GetBool() and not variables.mat_disable_bloom:GetBool())
        assert(variables.mat_bumpmap:GetBool() and variables.mat_specular:GetBool())
        if scenario == "leaving" then
            hooks.ShutDown()
            assert(not submitted and not requested and not NativeLoaderSM3Active)
        elseif scenario == "reenter" or scenario == "turnaround" then
            -- Fixed materials are ready. The previous water and lighting values are still queued.
            switch()
            if scenario == "turnaround" then
                for _ = 1, 20 do step(1) if not submitted then break end end
                assert(source and not submitted and active and requested and not NativeLoaderSM3Active)
                -- Reverse before the fixed material acknowledgement reaches Lua.
                switch()
                step(4, true)
                assert(not submitted, "a pending return to fixed materials was cancelled")
            end
            for _ = 1, 20 do step(1) if not NativeLoaderRasterActive then break end end
            assert(not source and not submitted and active and requested and not NativeLoaderRasterActive)
            assert(#pending > 0 and variables.r_WaterDrawReflection:GetBool())
            if scenario == "reenter" then switch() end
            step(10, true)
            assert(not submitted and not NativeLoaderRasterActive, "re-entered before queued restores ran")
            for _ = 1, 16 do step(1) if not requested or submitted then break end end
            assert(active and not requested and not submitted, "the renderer never received the return request")
            step(12, true)
            assert(not requested and not submitted, "new reload before a traced frame was acknowledged")
            step(30)
            assert(source and NativeLoaderSM3Active and variables.r_shadows:GetBool())
            assert(calls == 3 and table.concat(events, ",") == "source,rtx,source")
            assert(variables.r_WaterDrawReflection:GetBool() and variables.r_3dsky:GetBool())
            assert(not variables.mat_softwareskin:GetBool())
            switch()
        else
            switch()
            step(9, true)
            assert(not submitted and source and active and requested and NativeLoaderRasterActive)
        end
    end
    step(30)
    checkOriginals()
    if scenario == "sm3" then assert(table.concat(selected, ",") == "sm3,fixed") end
    if scenario == "reenter" or scenario == "turnaround" then
        assert(table.concat(selected, ",") == "sm3,fixed,sm3,fixed")
    end
elseif scenario == "busy" then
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
