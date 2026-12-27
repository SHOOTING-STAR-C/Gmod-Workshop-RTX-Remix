-- One local switch for the lifetime of this game process. An ordinary Remix start still selects RTX.
-- RasterV1 reads the renderer that submitted the last frame, separately from a pending request.
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then return end
if not nlengineguard or type(nlengineguard.RasterV1) ~= "function" then return end
local control = nlengineguard.RasterV1
local enabled = CreateClientConVar("nativeloader_rtx", "1", false, false,
    "Use RTX path tracing this session. 0 draws the map with Source lighting.", 0, 1)
-- Source removes Lua convars at a change of level. Read the process choice, then wait for this
-- map to finish initialising before applying it to a fresh set of lighting and visibility settings.
if select(7, control()) == true then enabled:SetBool(false) end
local ready, leaving, saved, shadowsAt, shadowsFrame, resumeAt
local nextCheck, changedAt = 0, 0
local function schedule()
    changedAt = RealTime() + 0.12
    nextCheck = 0
end
cvars.AddChangeCallback("nativeloader_rtx", schedule, "nativeloader_renderer")

-- Restore only reversible lighting and visibility settings. The D3D device and its shader model,
-- skinning path, depth allocations and render guards must stay intact for the return to RTX.
local settings = {
    { "r_3dsky", "1" }, { "r_novis", "0" }, { "r_frustumcullworld", "1" }, { "r_occlusion", "1" },
    { "r_entityclips", "1" }, { "r_radiosity", "4" }, { "r_lightinterp", "1" },
    { "rtx_patch_forcenovis", "0" }, { "rtx_patch_vis_pas", "0" }, { "rtx_patch_frustumcull_engine", "0" },
    { "rtx_patch_frustumcull_client", "0" }, { "rtx_patch_cullnode", "0" },
    { "rtx_patch_brush_backfaces", "0" }, { "rtx_patch_world_backfaces1", "0" },
    { "rtx_patch_world_backfaces2", "0" }, { "rtx_patch_skip_world_draw", "0" },
}
local function value(name)
    local cv = GetConVar(name)
    return cv and cv:GetString() or nil
end
local function set(name, target)
    local cv = GetConVar(name)
    if not cv or not target or cv:GetString() == target then return end
    if name == "r_3dsky" and target ~= "0" then
        local warning = value("rtx_show_3dsky_warning")
        if warning and warning ~= "0" then
            RunConsoleCommand("rtx_show_3dsky_warning", "0")
            RunConsoleCommand(name, target)
            RunConsoleCommand("rtx_show_3dsky_warning", warning)
            return
        end
    end
    if not pcall(cv.SetString, cv, target) then RunConsoleCommand(name, target) end
end
local function sync()
    if type(RTX_SyncPatches) == "function" then pcall(RTX_SyncPatches) end
end

local function enter()
    saved = { r_shadows = value("r_shadows") }
    NativeLoaderRasterActive = true
    for _, setting in ipairs(settings) do saved[setting[1]] = value(setting[1]) end
    for _, setting in ipairs(settings) do set(setting[1], setting[2]) end
    sync()
    -- Enabling shadows in the same frame as the visibility change can terminate the Source renderer.
    -- Wait for both elapsed time and actual frame progress. A second press cancels the pending work.
    shadowsAt, shadowsFrame = RealTime() + 0.55, FrameNumber() + 4
    hook.Run("NativeLoaderRendererChanged", false)
end
local function restore()
    shadowsAt, shadowsFrame = nil, nil
    if not saved then return end
    if saved.r_shadows then RunConsoleCommand("r_shadows", saved.r_shadows) end
    for _, setting in ipairs(settings) do set(setting[1], saved[setting[1]]) end
    saved = nil
    sync()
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
    local want = not enabled:GetBool()
    if want and busy() then
        if NLVR then enabled:SetBool(true) end
        return
    end
    if want then
        resumeAt = nil
        if not requested then control(true) return end
        if not active then return end
        if not saved then enter() end
        if shadowsAt and now >= shadowsAt and FrameNumber() >= shadowsFrame then
            shadowsAt = nil
            if saved.r_shadows == "0" then RunConsoleCommand("r_shadows", "1") end
        end
    else
        if saved then
            restore()
            -- Let queued cvars and the water materials reach the engine before tracing any world draws.
            resumeAt = now + 0.2
        end
        if resumeAt and now < resumeAt then return end
        if requested then control(false) end
        resumeAt = nil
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
    restore()
    control(false, true)
end)

local function toggle()
    enabled:SetBool(not enabled:GetBool())
end
concommand.Add("nativeloader_rtx_toggle", toggle)
NativeLoaderRenderer = { toggle = toggle, status = control }
