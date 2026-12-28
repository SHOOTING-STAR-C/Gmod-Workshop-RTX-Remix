-- One local switch for the lifetime of this game process. An ordinary Remix start still selects RTX.
-- RasterV1 reads the renderer that submitted the last frame, separately from a pending request.
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then return end
if not nlengineguard or type(nlengineguard.RasterV1) ~= "function" then return end
local control = nlengineguard.RasterV1
local shaders = nlengineguard.SourceShadersV1
local enabled = CreateClientConVar("nativeloader_rtx", "1", false, false,
    "Use RTX path tracing this session. 0 draws the map with Source lighting.", 0, 1)
-- Source removes Lua convars at a change of level. Read the process choice, then wait for this
-- map to finish initialising before applying it to a fresh set of lighting and visibility settings.
local startSource = select(7, control()) == true and not NLVR
if startSource then enabled:SetBool(false) end
local ready, leaving, saved, enterFrame, shadowsAt, shadowsFrame, resumeAt, resumeFrame, returning, wasSource
local nextCheck, changedAt = 0, 0
local function schedule()
    changedAt = RealTime() + 0.12
    nextCheck = 0
end
cvars.AddChangeCallback("nativeloader_rtx", schedule, "nativeloader_renderer")

-- Keep the D3D device, HDR and the map's lightmaps. Only the confirmed DX9 path needs the
-- reflection cameras. Clear the traced water replacements before the native material reload.
local settings = {
    { "r_3dsky", "1" }, { "r_novis", "0" }, { "r_frustumcullworld", "1" }, { "r_occlusion", "1" },
    { "r_entityclips", "1" }, { "r_radiosity", "4" }, { "r_lightinterp", "1" },
    { "rtx_patch_forcenovis", "0" }, { "rtx_patch_vis_pas", "0" }, { "rtx_patch_frustumcull_engine", "0" },
    { "rtx_patch_frustumcull_client", "0" }, { "rtx_patch_cullnode", "0" },
    { "rtx_patch_brush_backfaces", "0" }, { "rtx_patch_world_backfaces1", "0" },
    { "rtx_patch_world_backfaces2", "0" }, { "rtx_patch_skip_world_draw", "0" },
}
if shaders then
    settings[#settings+1] = { "r_WaterDrawReflection", "1" }
    settings[#settings+1] = { "r_WaterDrawRefraction", "1" }
    settings[#settings+1] = { "r_waterforceexpensive", "1" }
    settings[#settings+1] = { "r_drawmodeldecals", "1" }
    settings[#settings+1] = { "mat_disable_bloom", "0" }
    settings[#settings+1] = { "mat_softwareskin", "0" }
end
local function value(name)
    local cv = GetConVar(name)
    return cv and cv:GetString() or nil
end
-- A rapid reversal can arrive before the game applies a console command. Append
-- the restore to that same queue even if the convar still shows the saved value.
local queued = {}
local function set(name, target)
    local cv = GetConVar(name)
    if not cv or not target then return end
    if queued[name] then
        queued[name] = nil
        RunConsoleCommand(name, target)
        return
    end
    if cv:GetString() == target then return end
    if name == "r_3dsky" and target ~= "0" then
        local warning = value("rtx_show_3dsky_warning")
        if warning and warning ~= "0" then
            queued[name] = true
            RunConsoleCommand("rtx_show_3dsky_warning", "0")
            RunConsoleCommand(name, target)
            RunConsoleCommand("rtx_show_3dsky_warning", warning)
            return
        end
    end
    if not pcall(cv.SetString, cv, target) then
        queued[name] = true
        RunConsoleCommand(name, target)
    end
end
local function sync()
    if type(RTX_SyncPatches) == "function" then pcall(RTX_SyncPatches) end
end

-- Source quality is independent even when the upscaler and interpolator
-- follow the live RTX choices. Publish all three together on the next tick.
local profile = nlengineguard.SourceProfileV1
local method, quality, generator
local dirty, retryAA = true, 0
local function changed()
    dirty, nextCheck, retryAA = true, 0, 0
end
if profile then
    local function choice(key, description, limit)
        local name = "nativeloader_source_" .. key
        local cv = CreateClientConVar(name, "0", true, false, description, 0, limit)
        cvars.AddChangeCallback(name, changed, "nativeloader_renderer")
        return cv
    end
    method = choice("upscaler", "Source upscaler. 0 follows RTX, 1 off, 2 DLSS, 3 FSR.", 3)
    quality = choice("quality", "Source input. 0 full resolution, 1 quality, 2 balanced, 3 performance, 4 ultra performance.", 4)
    generator = choice("frame_generation", "Source frame generation. 0 follows RTX, 1 off, 2 DLSS-G, 3 FSR.", 3)
    concommand.Add("nativeloader_source_reset", function()
        method:SetInt(0)
        quality:SetInt(0)
        generator:SetInt(0)
    end)
end

local function singleSample()
    if enabled:GetBool() or returning or leaving or not NativeLoaderDX9Active or not profile then return true end
    local up, fg = method:GetInt(), generator:GetInt()
    if up > 1 or fg > 1 then return true end
    if up == 1 and fg == 1 then return false end
    -- Only consult the live options if a player actually set MSAA and one
    -- of the choices follows RTX. Treat an unknown configuration as unsafe.
    if not RemixConfig or type(RemixConfig.GetUpscalingState) ~= "function" then return true end
    local ok, s = pcall(RemixConfig.GetUpscalingState)
    return not ok or type(s) ~= "table" or not s.ready
        or (up == 0 and s.upscaler ~= 0) or (fg == 0 and s.frame_generation ~= 0)
end
local function resetSamples(now)
    if now < retryAA then return false end
    local aa = (tonumber(value("mat_antialias")) or 0) > 1
    local extra = (tonumber(value("mat_aaquality")) or 0) ~= 0
    if (aa or extra) and singleSample() then
        if extra then RunConsoleCommand("mat_aaquality", "0") end
        if aa then RunConsoleCommand("mat_antialias", "0") end
        retryAA = now + 0.25
        return false
    end
    return true
end
local function configure(now)
    if not resetSamples(now) then return false end
    if dirty and profile then
        dirty = not profile(method:GetInt(), quality:GetInt(), generator:GetInt())
    end
    return true
end
-- Select Source before the first playable view. Keep material changes behind
-- the usual map-ready and frame barriers, including for menu launches.
if configure(RealTime()) and startSource and profile and shaders then control(true) end

-- A remaster's PreRender can immediately undo Source's sky and visibility
-- settings. Match the active hook to its owner, not an arbitrary table left
-- over from a previous map. The older Backrooms script has no stock mode.
local function suspendMap()
    if not hook.GetTable then return end
    local before = hook.GetTable().PreRender or {}
    for id, callback in pairs(before) do
        local name = type(id) == "string" and id:match("^([A-Z0-9]+RTX)_EngineSettings$")
        local map = name and name ~= "BRRTX" and rawget(_G, name)
        if type(map) == "table" and type(callback) == "function" and rawget(map, "ApplyEngineSettings") == callback
            and type(rawget(map, "RestoreEngineSettings")) == "function" and type(rawget(map, "scopedSaved")) == "table"
            and not map.stock and (not map.map or map.map == game.GetMap())
            and (name ~= "AGRTX" or game.GetMap() == "gm_csgoagency") then
            local savedMap = { name = name, owner = map, stock = map.stock }
            map.stock = true
            -- Construct and Flatgrass bind tagged textures and UVs on load
            -- and three more times. The timer ignores stock mode and can
            -- overwrite native materials in the middle of a Source visit.
            if name == "CFRTX" and (map.map == "gm_construct" or map.map == "gm_flatgrass")
                and map.started and map.tagData and type(map.BindTags) == "function" then
                savedMap.bind = map.BindTags
                local task = name .. "_Settings"
                if (timer.TimeLeft(task) or 0) > 0 then
                    -- Pause can change the timer without returning true.
                    -- A negative remaining time is the engine's acknowledgement.
                    timer.Pause(task)
                    if (timer.TimeLeft(task) or 0) < 0 then savedMap.timer = task end
                end
            end
            return savedMap
        end
    end
end

local function resumeMap(state)
    if not state or rawget(_G, state.name) ~= state.owner then return end
    local map = state.owner
    local owned = map.stock == true
    if owned then map.stock = state.stock end
    if leaving then return end
    if state.timer and (timer.TimeLeft(state.timer) or 0) < 0 then timer.UnPause(state.timer) end
    -- ReloadMaterials discarded the live bindings. Restore them only after
    -- fixed materials are back and before the first traced frame. Never
    -- modify world materials while disconnecting.
    if owned and state.bind and map.started and map.BindTags == state.bind then
        local ok, problem = pcall(state.bind)
        if not ok then
            MsgN("[nativeloader] Unable to restore map textures: " .. tostring(problem))
        elseif type(map.SyncTagCategories) == "function" then
            pcall(map.SyncTagCategories)
        end
    end
end

local function enter()
    enterFrame = FrameNumber()
    saved = { r_shadows = value("r_shadows") }
    NativeLoaderRasterActive = true
    for _, setting in ipairs(settings) do saved[setting[1]] = value(setting[1]) end
    saved.remaster = suspendMap()
    for _, setting in ipairs(settings) do set(setting[1], setting[2]) end
    sync()
    -- Enabling shadows in the same frame as the visibility change can terminate the Source renderer.
    -- Wait for both elapsed time and actual frame progress. A second press cancels the pending work.
    shadowsAt, shadowsFrame = RealTime() + 0.55, FrameNumber() + 4
    hook.Run("NativeLoaderRendererChanged", false)
end
local function restore()
    shadowsAt, shadowsFrame, returning, wasSource = nil, nil, nil, nil
    if not saved then return end
    if saved.r_shadows then RunConsoleCommand("r_shadows", saved.r_shadows) end
    for _, setting in ipairs(settings) do set(setting[1], saved[setting[1]]) end
    resumeMap(saved.remaster)
    saved, queued = nil, {}
    sync()
    NativeLoaderDX9Active, NativeLoaderSM3Active = false, false
    NativeLoaderRasterActive = false
    if not leaving then hook.Run("NativeLoaderRendererChanged", true) end
end
local function busy()
    if NLVR then return true end
    local poster = nlengineguard.PosterStatus and nlengineguard.PosterStatus()
    return poster and (poster.state == "starting" or poster.state == "rendering")
end
local function update()
    if leaving then return end
    local now = RealTime()
    if now < nextCheck or now < changedAt then return end
    nextCheck = now + 0.1
    if not configure(now) or not ready or CurTime() < ready then return end
    local active, requested = control()
    if active == nil then return end
    -- Once a return has begun, finish it even if a click or a renderer hook has
    -- changed the user's choice. The fixed water and lighting commands must run
    -- before tracing. Do not begin another reload on the old raster presentation.
    if resumeAt then
        if now < resumeAt or FrameNumber() < resumeFrame then return end
        if requested then control(false) return end
        if active then return end
        resumeAt, resumeFrame = nil, nil
        return
    end
    local want = not returning and not enabled:GetBool()
    if want and busy() then
        if NLVR then enabled:SetBool(true) end
        return
    end
    if want then
        if not requested then control(true) return end
        if not active then return end
        if not saved then enter() end
        if shaders then
            -- Let Source apply the reflection and skinning settings and finish
            -- releasing the traced water before asking for a new vertex layout.
            if FrameNumber() == enterFrame then return end
            local installed, observed = shaders(true)
            if not installed then return end
            -- Screen effects need the stock DX9 family. A particular material
            -- can use an older shader even on a device that supports model 3.
            NativeLoaderSM3Active = observed == true
            if not NativeLoaderDX9Active then
                NativeLoaderDX9Active = true
                shadowsAt, shadowsFrame = now + 0.55, FrameNumber() + 4
                hook.Run("NativeLoaderShaderChanged", true)
            end
        end
        if shadowsAt and now >= shadowsAt and FrameNumber() >= shadowsFrame then
            shadowsAt = nil
            if saved.r_shadows == "0" then RunConsoleCommand("r_shadows", "1") end
        end
    else
        if saved then
            if shaders then
                if not returning then
                    returning = true
                    -- Lua can render another screen effect between the native
                    -- change and the next poll. Stop those draws before the change.
                    wasSource = NativeLoaderDX9Active
                    NativeLoaderDX9Active, NativeLoaderSM3Active = false, false
                    if saved.r_shadows == "0" then RunConsoleCommand("r_shadows", "0") end
                end
                if shaders(false) then return end
                if wasSource then hook.Run("NativeLoaderShaderChanged", false) end
            end
            restore()
            -- Let queued cvars and the water materials reach the engine before tracing any world draws.
            resumeAt, resumeFrame = RealTime() + 0.2, FrameNumber() + 1
            return
        end
        if requested then control(false) end
    end
    if not want and not active then nextCheck = now + 0.5 end
end
hook.Add("Think", "nativeloader_renderer", update)
hook.Add("InitPostEntity", "nativeloader_renderer", function()
    -- Map water finishes collecting its surfaces two game seconds after InitPostEntity.
    -- Wall time can elapse inside a blocking load before those timers or the sky settings run.
    ready = CurTime() + 2.75
    changedAt = RealTime()
end)
hook.Add("ShutDown", "nativeloader_renderer", function()
    leaving = true
    retryAA = 0
    resetSamples(RealTime())
    if shaders then shaders(false) end
    restore()
    control(false, true)
end)

local function toggle()
    enabled:SetBool(not enabled:GetBool())
end
concommand.Add("nativeloader_rtx_toggle", toggle)
NativeLoaderRenderer = { toggle = toggle, status = control, profiles = profile ~= nil }
