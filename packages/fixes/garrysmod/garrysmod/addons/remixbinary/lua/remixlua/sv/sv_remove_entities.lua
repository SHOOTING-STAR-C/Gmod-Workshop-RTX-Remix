-- A planar reflection takes the main view away from Remix. Keep the map entity and its
-- inputs intact. The local host needs it in the PVS again when Source renders the scene.
local hidden = setmetatable({}, { __mode = "k" })
local function programmable()
    return nlengineguard and nlengineguard.SourceShadersV1 and nlengineguard.SourceShadersV1() == true or false
end
local function show(ent, ply, enabled)
    if not IsValid(ent) or not IsValid(ply) or not (game.SinglePlayer() or ply:IsListenServerHost()) then return end
    if not enabled then
        if hidden[ent] == ply then return end
        ent:SetPreventTransmit(ply, true)
        hidden[ent] = ply
    elseif hidden[ent] == ply then
        ent:SetPreventTransmit(ply, false)
        hidden[ent] = nil
    end
end
local function update(ply)
    local enabled = programmable()
    for _, ent in ipairs(ents.FindByClass("func_reflective_glass")) do show(ent, ply, enabled) end
end
local previous = false
hook.Add("PlayerInitialSpawn", "RTX_ReflectiveGlass", update)
hook.Add("OnEntityCreated", "RTX_ReflectiveGlass", function(ent)
    if ent:GetClass() ~= "func_reflective_glass" then return end
    timer.Simple(0, function()
        for _, ply in ipairs(player.GetHumans()) do show(ent, ply, programmable()) end
    end)
end)
hook.Add("Think", "RTX_ReflectiveGlass", function()
    local active = programmable()
    if active == previous then return end
    previous = active
    for _, ply in ipairs(player.GetHumans()) do update(ply) end
end)
