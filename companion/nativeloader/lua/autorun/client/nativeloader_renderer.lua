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
if select(7, control()) == true then enabled:SetBool(false) end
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

local function enter()
    enterFrame = FrameNumber()
    saved = { r_shadows = value("r_shadows") }
    NativeLoaderRasterActive = true
    for _, setting in ipairs(settings) do saved[setting[1]] = value(setting[1]) end
    -- Agency draws its full-size skyline for Remix. Its PreRender would also
    -- turn off Source's sky camera and force PAS visibility on every frame.
    -- Use the remaster's own stock mode before changing either setting.
    local agency = AGRTX
    if type(agency) == "table" and not agency.stock and game.GetMap() == "gm_csgoagency"
        and type(agency.ApplyEngineSettings) == "function" and type(agency.RestoreEngineSettings) == "function" then
        saved.agency, saved.agencyStock = agency, agency.stock
        agency.stock = true
    end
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
    if saved.agency and saved.agency == AGRTX and saved.agency.stock == true then
        saved.agency.stock = saved.agencyStock
    end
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
    if leaving or not ready or CurTime() < ready then return end
    local now = RealTime()
    if now < nextCheck or now < changedAt then return end
    nextCheck = now + 0.1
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
    if shaders then shaders(false) end
    restore()
    control(false, true)
end)

local function toggle()
    enabled:SetBool(not enabled:GetBool())
end
concommand.Add("nativeloader_rtx_toggle", toggle)
NativeLoaderRenderer = { toggle = toggle, status = control }
