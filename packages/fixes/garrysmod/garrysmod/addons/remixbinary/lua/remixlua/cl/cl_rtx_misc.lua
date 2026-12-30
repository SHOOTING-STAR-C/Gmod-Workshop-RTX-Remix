
-- ConVars
local cv_enabled = CreateClientConVar("rtx_pseudoplayer", 1, true, false)
local cv_pseudoweapon = CreateClientConVar("rtx_pseudoweapon", 1, true, false)

-- Entity references
local pseudoplayer_entity = nil
local pseudoweapon_entity = nil
local cv_disablevertexlighting = CreateClientConVar("rtx_disablevertexlighting", 0, true, false)
local cv_disablevertexlighting_old = CreateClientConVar("rtx_disablevertexlighting_old", 0, true, false)
local cv_experimental_manuallight = CreateClientConVar("rtx_experimental_manuallight", 0, true, false)
local cv_experimental_mightcrash_combinedlightingmode = CreateClientConVar("rtx_experimental_mightcrash_combinedlightingmode", 0, false, false)
local cv_disable_when_unsupported = CreateClientConVar("rtx_disable_when_unsupported", 1, false, false)

-- Light system cache
local lastLightUpdate = 0
local LIGHT_UPDATE_INTERVAL = 1.0

-- Halos need GMod's own shaders. The remove-halo part holds them back while tracing; hold back what another add-on
-- has put in their place since, too.
local heldHalo
local function HoldHalos()
    local submit = halo.Add
    if submit == heldHalo then return end
    heldHalo = function(...)
        if NativeLoaderDX9Active and submit then return submit(...) end
    end
    halo.Add = heldHalo
end
HoldHalos()

-- Pseudoplayer management
local function CreatePseudoplayer()
    if IsValid(pseudoplayer_entity) then
        return -- Already exists
    end
    
    pseudoplayer_entity = ents.CreateClientside("rtx_pseudoplayer")
    if IsValid(pseudoplayer_entity) then
        pseudoplayer_entity:Spawn()
        DebugPrint("[gmRTX] - Pseudoplayer created")
        
        -- Trigger auto-categorization after a short delay
        timer.Simple(3, function()
            RunConsoleCommand("rtx_categorize_pseudoplayer")
        end)
    else
        DebugPrint("[gmRTX] - Failed to create pseudoplayer")
    end
end

local function RemovePseudoplayer()
    if IsValid(pseudoplayer_entity) then
        pseudoplayer_entity:Remove()
        pseudoplayer_entity = nil
        DebugPrint("[gmRTX] - Pseudoplayer removed")
    end
end

-- Pseudoweapon management
local function CreatePseudoweapon()
    if IsValid(pseudoweapon_entity) then
        return -- Already exists
    end
    
    pseudoweapon_entity = ents.CreateClientside("rtx_pseudoweapon")
    if IsValid(pseudoweapon_entity) then
        pseudoweapon_entity:Spawn()
        DebugPrint("[gmRTX] - Pseudoweapon created")
        
        -- Trigger auto-categorization after a short delay
        timer.Simple(3, function()
            RunConsoleCommand("rtx_categorize_pseudoweapon")
        end)
    else
        DebugPrint("[gmRTX] - Failed to create pseudoweapon")
    end
end

local function RemovePseudoweapon()
    if IsValid(pseudoweapon_entity) then
        pseudoweapon_entity:Remove()
        pseudoweapon_entity = nil
        DebugPrint("[gmRTX] - Pseudoweapon removed")
    end
end

-- ConVar callback for pseudoplayer toggle
cvars.AddChangeCallback("rtx_pseudoplayer", function(convar, oldValue, newValue)
    if tonumber(newValue) == 1 then
        CreatePseudoplayer()
    else
        RemovePseudoplayer()
    end
end, "RTX_PseudoplayerToggle")

-- ConVar callback for pseudoweapon toggle
cvars.AddChangeCallback("rtx_pseudoweapon", function(convar, oldValue, newValue)
    if tonumber(newValue) == 1 then
        CreatePseudoweapon()
    else
        RemovePseudoweapon()
    end
end, "RTX_PseudoweaponToggle")

-- Entity management

-- DrawFix runs for every draw of every entity (and with r_novis that is every entity on the
-- map), so it avoids per-draw allocation: Material() is a lookup plus a new userdata each call,
-- and GetMaterials() builds a table of every material name. GMod answers ent:Method() and
-- ent.field through a Lua function, so what every draw needs is asked of the metatable (of the
-- entity's own type first: another add-on may have given players or weapons a function of their
-- own) and kept in a table of this file.
local ENTITY = FindMetaTable("Entity")
local bor = bit.bor
local overrideMaterials = {}
local function OverrideMaterial(name)
    local mat = overrideMaterials[name]
    if mat == nil then
        mat = Material(name)
        overrideMaterials[name] = mat
    end
    return mat
end

-- How many material slots a model has. All entities of a model share the answer for half a second.
local slotCounts = {}
local function SlotCount(ent, model, now, methods)
    local known = model and slotCounts[model]
    if known and now < known.refresh then return known.count end
    local count = #(methods.GetMaterials or ENTITY.GetMaterials)(ent)
    if known then
        known.count, known.refresh = count, now + 0.5
    elseif model then
        slotCounts[model] = { count = count, refresh = now + 0.5 }
    end
    return count
end

-- Sub-material overrides change rarely; an entity's list is read again twice a second. Its slots and materials lie in
-- turn from 1 on, `count` of each. Entities spawned together come due a little apart, never later than half a second.
local overrideLists = setmetatable({}, { __mode = "k" })
-- A client-only model can have empty network strings after SetMaterial or SetSubMaterial.
-- Keep its local overrides in both renderers, using the index we already read for scheduling.
local function LocalBindings(list)
    if list.clientOnly or NativeLoaderRasterActive then
        return NativeLoaderRenderGuard and NativeLoaderRenderGuard.LocalModelMaterial
    end
end
local function SubMaterialOverrides(ent, methods)
    local now = RealTime()
    local model = (methods.GetModel or ENTITY.GetModel)(ent)
    local list = overrideLists[ent]
    if list and now < list.refresh and list.model == model then return list, LocalBindings(list) end
    if not list then
        list = { model = model, refresh = 0, count = 0 }
        overrideLists[ent] = list
    end
    local index = ENTITY.EntIndex(ent)
    list.clientOnly = index == -1
    list.model, list.refresh = model, now + 0.5 - (index % 16) * 0.01
    local bindings = LocalBindings(list)
    local getSubMaterial, count, last = methods.GetSubMaterial or ENTITY.GetSubMaterial, 0, list.count
    for slot = 0, SlotCount(ent, model, now, methods) - 1 do
        local sub = getSubMaterial(ent, slot)
        if sub == "" and bindings then sub = bindings(ent, slot) or "" end
        if sub ~= "" then
            count = count + 1
            list[count * 2 - 1], list[count * 2] = slot, OverrideMaterial(sub)
        end
    end
    for i = count * 2 + 1, last * 2 do list[i] = nil end
    list.count = count
    return list, bindings
end

-- RenderOverride bypasses the usual local-player veto. Remember only the
-- local world entities for this colour pass. Never change an entity's no-draw
-- flag, its model or a material that another player's gun may share.
local ownBody, ownWeapon, ownAttachment
local function endWorld()
    ownBody, ownWeapon, ownAttachment = nil, nil, nil
end
local function beginWorld(depth, _, sky3D)
    endWorld()
    if depth or sky3D or NativeLoaderRasterActive == true or render.GetRenderTarget() then return end
    local player = LocalPlayer()
    if not IsValid(player) or not player:Alive() or player:GetObserverMode() ~= OBS_MODE_NONE
        or player:GetViewEntity() ~= player or player:ShouldDrawLocalPlayer() then return end
    if EyePos():DistToSqr(player:EyePos()) > 32 * 32 then return end
    ownBody, ownWeapon = player, player:GetActiveWeapon()
    if IsValid(ownWeapon) then ownAttachment = ownWeapon.WMEnt end
end
hook.Add("PreDrawOpaqueRenderables", "RTXLocalWorld", beginWorld)
hook.Add("PreDrawTranslucentRenderables", "RTXLocalWorld", beginWorld)
hook.Add("PostDrawOpaqueRenderables", "RTXLocalWorld", endWorld)
hook.Add("PostDrawTranslucentRenderables", "RTXLocalWorld", endWorld)
hook.Add("PreDrawViewModels", "RTXLocalWorld", endWorld)
hook.Add("PostRender", "RTXLocalWorld", endWorld)

local function DrawFix(self, flags)
    local traced = not NativeLoaderRasterActive
    if traced then
        if ownBody and (self == ownBody or self == ownWeapon or self == ownAttachment) and not render.GetRenderTarget() then return end
        if cv_experimental_manuallight:GetBool() then return end
        render.SuppressEngineLighting(cv_disablevertexlighting:GetBool())
    end
    -- Handle material overrides
    local methods = getmetatable(self) or ENTITY
    local material = (methods.GetMaterial or ENTITY.GetMaterial)(self)
    local subs, bindings = SubMaterialOverrides(self, methods)
    if material == "" and bindings then material = bindings(self, -1) or "" end
    if material ~= "" then
        render.MaterialOverride(OverrideMaterial(material))
    end

    -- Handle submaterials
    local count = subs.count
    for i = 1, count do
        render.MaterialOverrideByIndex(subs[i * 2 - 1], subs[i * 2])
    end

    -- Draw the model with static lighting (handle nil flags from infmap addon). bor, not +:
    -- flags that already carry STUDIO_STATIC_LIGHTING (16) would otherwise turn into STUDIO_WIREFRAME (32).
    local drawModel = methods.DrawModel or ENTITY.DrawModel
    drawModel(self, traced and bor(flags or 0, STUDIO_STATIC_LIGHTING) or (flags or 0))
    if traced or material ~= "" then render.MaterialOverride(nil) end
    -- Per-index overrides are global render state: clear them so they do not reach the next entity drawn.
    if count > 0 then render.MaterialOverrideByIndex() end
    if traced then render.SuppressEngineLighting(false) end
end

-- Keep material overrides on both sides. Never apply the RTX lighting flag in Source,
-- and leave brush entities and other add-ons' own renderers to the engine.
-- originalDraw has what an entity drew with before the fix (false: nothing of its own). aside has the entities that go
-- without the fix while Source draws, with what they have instead: only these get it on the return.
local originalDraw = setmetatable({}, { __mode = "k" })
local aside = setmetatable({}, { __mode = "k" })
local function FixupEntity(ent)
    if not IsValid(ent) or ent.RTXCustomDraw or ent.RenderOverride == DrawFix then return end
    local class = ent:GetClass()
    -- Drawing a viewmodel from RenderOverride can run its draw hooks twice.
    -- Hands already have their own pass. Proxy materials belong to their owners.
    if class == "viewmodel" or class == "predicted_viewmodel" or class == "gmod_hands"
        or class == "rtx_pseudoplayer" or class == "rtx_pseudoweapon" or class == "procedural_shard" then return end
    if class == "func_reflective_glass" then return end
    local own = ent.RenderOverride or false
    if NativeLoaderRasterActive and (own or class:sub(1, 5) == "func_") then aside[ent] = own return end
    originalDraw[ent] = own
    ent.RenderOverride = DrawFix
end

local function FixupEntities()
    for _, ent in pairs(ents.GetAll()) do
        FixupEntity(ent)
    end
end

hook.Add("NativeLoaderRendererChanged", "RTXEntityRenderer", function(traced)
    overrideLists = setmetatable({}, { __mode = "k" })
    overrideMaterials = {}
    -- RTXLoad turns the map's light off for the experimental option; Source needs it.
    if cv_experimental_manuallight:GetBool() then RunConsoleCommand("mat_fullbright", traced and "1" or "0") end
    if not traced then
        for ent, original in pairs(originalDraw) do
            if IsValid(ent) and ent.RenderOverride == DrawFix and (original or ent:GetClass():sub(1, 5) == "func_") then
                ent.RenderOverride = original or nil
                aside[ent] = original
            end
        end
        return
    end
    -- An owner that has changed or cleared its own draw since then keeps it, as without a switch.
    for ent, own in pairs(aside) do
        if IsValid(ent) and (ent.RenderOverride or false) == own then FixupEntity(ent) end
    end
    aside = setmetatable({}, { __mode = "k" })
end)

-- RTX initialization
local function RTXLoad()
    DebugPrint("[gmRTX] - Initializing Client")

    -- Set up console commands
    RunConsoleCommand("r_radiosity", "0")
    RunConsoleCommand("r_PhysPropStaticLighting", "1")
    RunConsoleCommand("r_colorstaticprops", "0")
    RunConsoleCommand("r_lightinterp", "0")
    RunConsoleCommand("mat_fullbright", cv_experimental_manuallight:GetBool() and "1" or "0")

    -- Create pseudoplayer if enabled
    if cv_enabled:GetBool() then
        CreatePseudoplayer()
    end
    
    -- Create pseudoweapon if enabled
    if cv_pseudoweapon:GetBool() then
        CreatePseudoweapon()
    end

    -- Initialize systems
    FixupEntities()
    HoldHalos()

end

-- Render hooks
local function PreRender()
    if NativeLoaderRasterActive == true then
        render.SuppressEngineLighting(false)
        return
    end

    render.SuppressEngineLighting(
        cv_disablevertexlighting_old:GetBool() or 
        cv_experimental_manuallight:GetBool()
    )

    if cv_experimental_mightcrash_combinedlightingmode:GetBool() then
        render.SuppressEngineLighting(false)
    end

    if cv_experimental_manuallight:GetBool() then
        -- DoCustomLights() - Function not implemented yet
        -- TODO: Implement custom lighting system
    end
end

-- Register hooks
hook.Add("InitPostEntity", "RTXReady", RTXLoad)
hook.Add("PreRender", "RTXPreRender", PreRender)
hook.Add("PreDrawOpaqueRenderables", "RTXPreRenderOpaque", PreRender)
hook.Add("PreDrawTranslucentRenderables", "RTXPreRenderTranslucent", PreRender)
hook.Add("OnEntityCreated", "RTXEntityFixups", FixupEntity)

-- Console commands
concommand.Add("rtx_fixnow", function()
    -- These are settings for tracing; Source has its own, and the return brings them back.
    if NativeLoaderRasterActive ~= true then RTXLoad() end
end)
concommand.Add("rtx_pseudoplayer_reload", function()
    RemovePseudoplayer()
    timer.Simple(0.1, function()
        if cv_enabled:GetBool() then
            CreatePseudoplayer()
        end
    end)
end)
concommand.Add("rtx_pseudoweapon_reload", function()
    RemovePseudoweapon()
    timer.Simple(0.1, function()
        if cv_pseudoweapon:GetBool() then
            CreatePseudoweapon()
        end
    end)
end)
concommand.Add("rtx_force_no_fullbright", function()
    render.SetLightingMode(0)
end)

-- Toggle RT -- 
if jit.arch == "x64" then
    local isRaytracingDisabledBySpawnmenu = false
    local spawnIconTimerName = "RTXFixes_ReenableRaytracingTimer"
    
    -- Hook into SpawniconGenerated: Disable RT while icons are generating
    hook.Add("SpawniconGenerated", "RTXFixes_HandleSpawniconGenerated", function(lastmodel, imagename, modelsleft)
        if NativeLoaderRasterActive == true then return end
        DebugPrint(string.format("[gmRTX] SpawniconGenerated hook called. Models left: %s, isRaytracingDisabledBySpawnmenu = %s", tostring(modelsleft), tostring(isRaytracingDisabledBySpawnmenu)))
        
        -- First, always cancel any pending timers to re-enable RT
        if timer.Exists(spawnIconTimerName) then
            timer.Remove(spawnIconTimerName)
            DebugPrint("[gmRTX] Cancelled timer to re-enable RT (new icons are being generated)")
        end
    
        -- Disable RT if it hasn't already been disabled by us
        if not isRaytracingDisabledBySpawnmenu then
            DebugPrint("[gmRTX] SpawniconGenerated hook: Disabling RT for icon generation...")
            local success, err = pcall(function()
                if RemixConfig and RemixConfig.SetRaytracing then
                    return RemixConfig.SetRaytracing(false)
                else
                    error("RemixConfig API not available")
                end
            end)
            if success then
                DebugPrint("[gmRTX] SpawniconGenerated hook: RemixConfig.SetRaytracing(false) call succeeded.")
                isRaytracingDisabledBySpawnmenu = true
            else
                DebugPrint("[gmRTX] SpawniconGenerated hook: Warning: Failed to disable raytracing. Error: " .. tostring(err))
            end
        end
    
        -- Start a timer to re-enable RT after a delay (similar to how the progress UI works)
        -- This will get constantly reset as long as icons are being generated
        timer.Create(spawnIconTimerName, 3, 1, function()
            if isRaytracingDisabledBySpawnmenu then
                DebugPrint("[gmRTX] Timer: Re-enabling RT after icon generation completed...")
                local success, err = pcall(function()
                    if RemixConfig and RemixConfig.SetRaytracing then
                        return RemixConfig.SetRaytracing(true)
                    else
                        error("RemixConfig API not available")
                    end
                end)
                if success then
                    DebugPrint("[gmRTX] Timer: RemixConfig.SetRaytracing(true) call succeeded.")
                    isRaytracingDisabledBySpawnmenu = false
                else
                    DebugPrint("[gmRTX] Timer: Warning: Failed to re-enable raytracing. Error: " .. tostring(err))
                    -- Even if the call fails, reset the flag
                    isRaytracingDisabledBySpawnmenu = false
                end
            else
                DebugPrint("[gmRTX] Timer: Skipped enabling RT (was not disabled by us).")
            end
        end)
    end)
    
    hook.Remove("FinishToolMode", "RTXFixes_EnableRTOnFinishToolMode")
    
    DebugPrint("[gmRTX] Spawnicon RT toggle hooks initialized (Using SpawniconGenerated + timer).")
    
    -- Test Toggle Command --
    local currentRaytracingState = true -- Assume it starts enabled (default)
    
    local function ToggleRaytracingCommand()
        if type(NativeLoaderRenderer) == "table" and type(NativeLoaderRenderer.toggle) == "function" then
            return NativeLoaderRenderer.toggle()
        end
        currentRaytracingState = not currentRaytracingState -- Flip the state
        DebugPrint("[gmRTX] Toggling raytracing via command. Setting enabled to: " .. tostring(currentRaytracingState))
        local success, err = pcall(function()
            if RemixConfig and RemixConfig.SetRaytracing then
                return RemixConfig.SetRaytracing(currentRaytracingState)
            else
                error("RemixConfig API not available")
            end
        end)
        if success then
            DebugPrint("[gmRTX] Successfully called RemixConfig.SetRaytracing.")
        else
            DebugPrint("[gmRTX] Warning: Failed to toggle raytracing via command. Error: " .. tostring(err))
            -- Flip state back if the call failed, so the next toggle attempt is correct
            currentRaytracingState = not currentRaytracingState
        end
    end
    concommand.Add("rtx_toggle_raytracing", ToggleRaytracingCommand)
    DebugPrint("[gmRTX] Added console command: rtx_toggle_raytracing")
    
    -- HUD notification for RT disabled state
    hook.Add("HUDPaint", "RTXFixes_RTDisabledNotification", function()
        if isRaytracingDisabledBySpawnmenu then
            -- Get screen dimensions
            local scrW, scrH = ScrW(), ScrH()
            
            -- Set up font and text
            local message = "RT Disabled (Building Spawnicons)"
            local font = "DermaLarge" -- Large built-in font
            surface.SetFont(font)
            local textW, textH = surface.GetTextSize(message)
            
            -- Position: upper right corner with some padding
            local padding = 20
            local x = scrW - textW - padding
            local y = padding
            
            -- Draw background
            local bgPadding = 10
            surface.SetDrawColor(0, 0, 0, 200) -- Semi-transparent black
            surface.DrawRect(x - bgPadding, y - bgPadding, textW + (bgPadding * 2), textH + (bgPadding * 2))
            
            -- Draw text
            surface.SetTextColor(255, 100, 100, 255) -- Red text
            surface.SetTextPos(x, y)
            surface.DrawText(message)
        end
    end)
else
    DebugPrint("[gmRTX] RT toggle features disabled: x64 required (current: " .. jit.arch .. ")")
end
