-- Run in a fresh PoC session via poc_session.py --lua ... --lua-shots 240.
-- Exercise the real panels. Do not write the player's graphics presets or the Remix config.
local cv = GetConVar("nativeloader_rtx")
local guard = nlengineguard and nlengineguard.RasterV1
local shaders = nlengineguard and nlengineguard.SourceShadersV1
-- A value that Lua writes on a material has to be there after every reload. No shader of this wall uses this one.
local painted, tint = Material("brick/brickwall001a"), Vector(0.5, 0.25, 0.75)
local lastActive, lastReplay
local function failed(reason)
    timer.Remove("NLRasterProbe")
    print("NL_RASTER_FAIL " .. tostring(reason))
    painted:SetVector("$color2", Vector(1, 1, 1))
    if cv then cv:SetBool(true) end
    print("NL_SHOT_DONE")
end
if not cv or not guard or not cv:GetBool() or not game.SinglePlayer() then
    failed("expected a fresh single-player RTX package")
    return
end

local before, liveWater, tracked, plane = {}
for _, key in ipairs({ "r_shadows", "r_3dsky", "r_novis", "r_radiosity", "r_frustumcullworld", "r_occlusion",
    "r_entityclips", "r_lightinterp", "rtx_patch_vis_pas", "rtx_patch_forcenovis", "rtx_patch_cullnode",
    "rtx_patch_frustumcull_engine", "rtx_patch_frustumcull_client", "rtx_patch_skip_world_draw",
    "rtx_patch_brush_backfaces", "rtx_patch_world_backfaces1", "rtx_patch_world_backfaces2",
    "rtx_show_3dsky_warning", "rtx_water_enable", "mat_dxlevel", "mat_hdr_level", "r_drawmodeldecals",
    "r_WaterDrawReflection", "r_WaterDrawRefraction", "r_waterforceexpensive", "mat_softwareskin",
    "mat_specular", "mat_bumpmap", "mat_fastnobump", "mat_disable_bloom", "r_unloadlightmaps", "r_dynamiclighting",
    "r_flashlightdepthtexture", "r_fastzreject", "r_worldlights", "cl_detaildist" }) do
    local item = GetConVar(key)
    if item then before[key] = item:GetString() end
end
painted:SetVector("$color2", tint)
-- A cleared integer used to abort every following write. Keep it separate from the wall used as a witness.
if CreateMaterial then
    local scratch = CreateMaterial("nl_switch_clear_flags", "UnlitGeneric", {["$basetexture"] = "color/white"})
    scratch:SetInt("$flags", bit.bxor(scratch:GetInt("$flags") or 0, 16))
    scratch:SetUndefined("$flags")
end
local function number(name)
    local item = GetConVar(name)
    return item and tonumber(item:GetString())
end

-- The engine can report the correct shader and still have lost the VGUI
-- brush or a remaster's actual texture bindings during ReloadMaterials.
local function textureName(material, slot)
    local tex = Material(material):GetTexture(slot)
    return tex and not tex:IsError() and tex:GetName() or nil
end
local function countTags()
    local count = 0
    for material, slots in pairs(CFRTX.tagData.materials or {}) do
        for slot, expected in pairs(slots) do
            if textureName(material, slot) == expected then count = count + 1 end
        end
    end
    return count
end
local checkMap = CFRTX and CFRTX.map == game.GetMap() and CFRTX.tagData and not CFRTX.stock
local originalTags = checkMap and countTags()
local remaining = checkMap and timer.TimeLeft("CFRTX_Settings")
local guiFix = GetConVar("rtx_fixgui")
local function verifyMaterials(label, active)
    if not active and guiFix and guiFix:GetBool() then
        for _, name in ipairs({ "vgui/white", "!VGUI_White" }) do
            assert(textureName(name, "$basetexture") == "vgui/white", label .. " missing UI brush " .. name)
        end
    end
    if not checkMap then return end
    assert(originalTags > 0, "remaster has no bound texture tags at startup")
    if active then
        assert(CFRTX.stock and countTags() == 0, label .. " remaster still active")
        assert(GetConVar("r_3dsky"):GetBool() and not GetConVar("rtx_patch_vis_pas"):GetBool(),
            label .. " Source visibility was overridden")
    else
        assert(not CFRTX.stock and countTags() >= originalTags, label .. " remaster textures not restored")
        if remaining and remaining > 0 then
            assert((timer.TimeLeft("CFRTX_Settings") or 0) >= 0, label .. " remaster timer left paused")
        end
    end
end

local function open(page)
    if gui.IsGameUIVisible() then gui.HideGameUI() end
    g_SpawnMenu:Open()
    spawnmenu.ActivateTool(page, true)
end
local function find(panel)
    if panel.DoClick and panel.m_strConVar == "nativeloader_rtx" then return panel end
    for _, child in ipairs(panel:GetChildren()) do
        local hit = find(child)
        if hit then return hit end
    end
end
local function click()
    local button = assert(find(spawnmenu.ActiveControlPanel()), "missing RTX checkbox")
    button:DoClick()
end
local function icon()
    local panel = vgui.Create("SpawnIcon")
    panel:SetSize(64, 64)
    panel:SetModel("models/props_c17/oildrum001.mdl")
    panel:RebuildSpawnIcon()
    timer.Simple(2, function() if IsValid(panel) then panel:Remove() end end)
end
local function verify(label, expected)
    local active, requested, width, height, upscaler, generator = guard()
    local wall = Material("brick/brickwall001a"):GetShader()
    local model = Material("models/props_c17/oil_drum001a"):GetShader()
    local water = Material("nature/water_canals_city"):GetShader()
    local family, observed
    if shaders then family, observed = shaders() end
    local level, supported = render.GetDXLevel(), render.SupportsPixelShaders_2_0()
    local writes = NativeLoaderRenderGuard and NativeLoaderRenderGuard.materialWrites
    print("NL_RASTER " .. util.TableToJSON({
        label = label, active = active, requested = requested, width = width, height = height,
        programmable = family, observed_sm3 = observed, wall = wall, model = model, water = water,
        level = level, shaders = supported, samples = GetConVar("mat_antialias"):GetInt(),
        upscaler = upscaler, generator = generator, output_width = ScrW(), output_height = ScrH(),
        fastzreject = number("r_fastzreject"), worldlights = number("r_worldlights"), detaildist = number("cl_detaildist"),
        writes = writes
    }))
    assert(active == expected and requested == active and cv:GetBool() ~= active, label .. " renderer")
    assert(GetConVar("mat_antialias"):GetInt() <= 1 and GetConVar("mat_aaquality"):GetInt() == 0,
        label .. " incompatible MSAA")
    -- Add-ons choose their materials by these answers: the traced picture takes no shaders (ADR 0246, ADR 0367).
    assert(supported == active and render.SupportsVertexShaders_2_0() == active and
        level == (active and GetConVar("mat_dxlevel"):GetInt() or 80), label .. " shader support reported as " .. level)
    if label == "start" and RTXWater and RTXWater.running then
        liveWater, tracked, plane = RTXWater, RTXWater.Ripples.tracked, RTXWater.Surface.planes[1]
    end
    if liveWater then
        assert(RTXWater == liveWater and liveWater.running and liveWater.Ripples.tracked == tracked
            and liveWater.Surface.planes[1] == plane, label .. " water simulation restarted")
        assert(liveWater.source == active, label .. " wrong water path")
    end
    verifyMaterials(label, active)
    local left = painted:GetVector("$color2")
    assert(left and left:DistToSqr(tint) < 0.0001, label .. " lost a value that Lua wrote on a material")
    if lastActive ~= nil and lastActive ~= active then
        assert(writes and writes ~= lastReplay, label .. " missing or stale material restore report")
    end
    assert(not writes or writes.failed == 0, label .. " could not write every material value again")
    lastActive, lastReplay = active, writes
    if active then
        assert(family and NativeLoaderDX9Active and wall == "LightmappedGeneric" and model == "VertexLitGeneric",
            label .. " Source shaders not bound")
        assert(observed and NativeLoaderSM3Active, label .. " missing paired SM3 world draw")
        assert(water:find("Water_DX9", 1, true) == 1, label .. " Source water not bound")
        for name, slot in pairs({ ["models/props_c17/oil_drum001a"] = "$bumpmap",
            ["concrete/concretefloor001a"] = "$bumpmap", ["nature/water_canals_city"] = "$normalmap" }) do
            local texture = Material(name):GetTexture(slot)
            assert(texture and texture:GetName():lower():find("normal", 1, true), label .. " missing normal for " .. name)
        end
        assert(GetConVar("mat_bumpmap"):GetBool() and GetConVar("mat_specular"):GetBool() and
            not GetConVar("mat_fastnobump"):GetBool(), label .. " normal or specular inputs missing")
        assert(NativeLoaderRasterActive and width > 0 and height > 0, label .. " missing scene")
        assert(not RTXWater or not next(RTXWater.original or {}), label .. " traced material still on map water")
        if GetConVar("nativeloader_source_quality") and GetConVar("nativeloader_source_quality"):GetInt() == 0 then
            assert(width == ScrW() and height == ScrH(), label .. " Source default below display size")
        end
    else
        assert(family == false and observed == false and wall == "LightmappedGeneric_DX6" and model == "VertexLitGeneric_DX7",
            label .. " fixed-function shaders not bound")
        for key, old in pairs(before) do
            assert(GetConVar(key):GetString() == old, label .. " changed " .. key)
        end
        assert(not (hook.GetTable().Think or {}).nativeloader_renderer, label .. " the controller works on with RTX settled")
    end
end
local steps = {
    { "start", false, function() open("nativeloader_start") end },
    { "off", true, click },
    { "settings", true, function() open("nativeloader_remix") end },
    { "back", false, click },
    { "rapid", false, function()
        click()
        timer.Simple(0.32, click)
        timer.Simple(0.65, click)
        timer.Simple(0.94, click)
    end },
    { "console", true, function() g_SpawnMenu:Close() RunConsoleCommand("rtx_toggle_raytracing") end },
    { "icons", true, icon, 5 },
    { "returned", false, function() RunConsoleCommand("nativeloader_rtx_toggle") end },
}
-- A switch stops the game for seconds, by the number of materials. Look once the picture has been settled for a while,
-- and after LIMIT real seconds whatever it shows then: verify() names what is wrong.
local LIMIT, SETTLED = 90, 2
local function settled(expected)
    local active, requested = guard()
    local family = shaders and shaders()
    return active == expected and requested == expected and (family == nil or family == expected)
        and (not expected or GetConVar("r_shadows"):GetBool())
end
local function wait(expected, least, done)
    local began, since = SysTime()
    timer.Create("NLRasterProbe", 0.1, 0, function()
        local now = SysTime()
        since = settled(expected) and (since or now) or nil
        if now - began < LIMIT and (now - began < least or not since or now - since < SETTLED) then return end
        timer.Remove("NLRasterProbe")
        done()
    end)
end
local index = 0
local function take()
    index = index + 1
    local step = steps[index]
    if not step then
        concommand.Remove("nl_shot_taken")
        painted:SetVector("$color2", Vector(1, 1, 1))
        print("NL_RASTER_PASS")
        print("NL_SHOT_DONE")
        return
    end
    local ok, problem = pcall(step[3])
    if not ok then failed(problem) return end
    wait(step[2], step[4] or 3, function()
        local passed, why = pcall(verify, step[1], step[2])
        if not passed then failed(why) return end
        print("NL_SHOT " .. step[1])
    end)
end
concommand.Add("nl_shot_taken", take)
timer.Simple(1, take)
