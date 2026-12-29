-- Re-enter Source from the hook which restores the traced water, with a screen effect active.
-- Use the hidden PoC session driver on a clean single-player gm_construct map.
local tag = "NativeLoaderReversalProbe"
local guard = nlengineguard
local cv = GetConVar("nativeloader_rtx")
local passes, target = 0, 10
local waiting, acknowledged, timerStart, readySince = false, false, SysTime()
local done = false
-- Real seconds for one direction. The material reload alone has taken up to 18 on a large install.
local LIMIT = 60
local function finish(ok, why)
    if done then return end
    done = true
    for _, event in ipairs({"Think", "NativeLoaderRendererChanged", "RenderScreenspaceEffects"}) do
        hook.Remove(event, tag)
    end
    if cv then cv:SetBool(true) end
    print(ok and "NL_REVERSAL_PASS" or "NL_REVERSAL_FAIL", passes, why)
    print("NL_SHOT_DONE")
end
if not game.SinglePlayer() or not cv or not cv:GetBool() or not guard or
    not guard.RasterV1 or not guard.SourceShadersV1 or not DrawColorModify then
    finish(false, "expected a fresh single-player SM3 package")
    return
end
local initial = {}
for _, name in ipairs({"r_shadows", "r_3dsky", "r_WaterDrawReflection", "r_WaterDrawRefraction",
    "mat_softwareskin", "mat_disable_bloom"}) do
    initial[name] = GetConVar(name):GetString()
end
local mono = {
    ["$pp_colour_addr"] = 0, ["$pp_colour_addg"] = 0, ["$pp_colour_addb"] = 0,
    ["$pp_colour_brightness"] = 0, ["$pp_colour_contrast"] = 1, ["$pp_colour_colour"] = 0,
    ["$pp_colour_mulr"] = 0, ["$pp_colour_mulg"] = 0, ["$pp_colour_mulb"] = 0
}
hook.Add("RenderScreenspaceEffects", tag, function() DrawColorModify(mono) end)
hook.Add("NativeLoaderRendererChanged", tag, function(traced)
    if traced then
        if not waiting or guard.SourceShadersV1() then finish(false, "unexpected fixed material transition") return end
        -- The water and material fixers run from this same hook. Change the preference
        -- immediately and check that the return still finishes before the next reload.
        if passes < target then RunConsoleCommand("nativeloader_rtx", "0") end
    elseif waiting then
        if not acknowledged then finish(false, "Source re-entered without a traced frame") return end
        waiting, readySince = false, nil
    end
end)
local function sample()
    if SysTime() - timerStart > LIMIT then finish(false, "timed out waiting for a renderer") return end
    local active, requested, w, h = guard.RasterV1()
    local programmable, observed = guard.SourceShadersV1()
    if waiting then
        if active or requested or programmable or observed or NativeLoaderRasterActive then return end
        if not acknowledged then
            acknowledged = true
            print("NL_REVERSAL_FIXED", passes, FrameNumber())
        end
        if passes == target then
            for name, old in pairs(initial) do
                if GetConVar(name):GetString() ~= old then finish(false, "changed " .. name) return end
            end
            finish(true, "all returns acknowledged")
        end
        return
    end
    if not (active and requested and programmable and observed and NativeLoaderSM3Active and w > 0 and h > 0) then return end
    -- RTX Water runs on in Source, with the map's own water on screen (ADR 0630). Wait for that hand-over.
    if not GetConVar("r_shadows"):GetBool() or (RTXWater and RTXWater.running and not RTXWater.source) then return end
    if Material("models/props_c17/oil_drum001a"):GetShader() ~= "VertexLitGeneric" or
        not Material("nature/water_canals_city"):GetShader():find("Water_DX9", 1, true) then
        finish(false, "wrong Source materials")
        return
    end
    readySince = readySince or SysTime()
    if SysTime() - readySince < 0.25 then return end
    passes = passes + 1
    print("NL_REVERSAL_SOURCE", passes, FrameNumber())
    waiting, acknowledged, timerStart = true, false, SysTime()
    RunConsoleCommand("nativeloader_rtx", "1")
end
hook.Add("Think", tag, function()
    local ok, err = pcall(sample)
    if not ok then finish(false, tostring(err)) end
end)
RunConsoleCommand("nativeloader_rtx", "0")
