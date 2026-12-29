-- A mirror (func_reflective_glass) makes the game draw the whole scene a second time, and that takes the world out of a
-- path traced picture. So no player is sent one: other players never, for this computer cannot know what theirs draws
-- with, and the local player only while Source draws, whose reflections need it. The entity itself stays with its inputs.
local CLASS, ID = "func_reflective_glass", "RTX_ReflectiveGlass"
local withheld = setmetatable({}, { __mode = "k" }) -- mirror -> the players it is kept from
local function programmable()
    return nlengineguard and nlengineguard.SourceShadersV1 and nlengineguard.SourceShadersV1() == true or false
end
local function show(ent, ply, source)
    if not IsValid(ent) or not IsValid(ply) then return end
    local from = withheld[ent]
    if not from then
        from = setmetatable({}, { __mode = "k" })
        withheld[ent] = from
    end
    local keep = not (source and (game.SinglePlayer() or ply:IsListenServerHost())) or nil
    if from[ply] == keep then return end
    ent:SetPreventTransmit(ply, keep == true)
    from[ply] = keep
end
local function update(ply)
    local source = programmable()
    for _, ent in ipairs(ents.FindByClass(CLASS)) do show(ent, ply, source) end
end
-- Only a map with a mirror looks at the renderer, and only where there is a renderer to look at.
local previous
local function watch()
    if previous ~= nil or not (nlengineguard and nlengineguard.SourceShadersV1) then return end
    previous = programmable()
    hook.Add("Think", ID, function()
        local source = programmable()
        if source == previous then return end
        previous = source
        for _, ply in ipairs(player.GetHumans()) do update(ply) end
    end)
end
hook.Add("PlayerInitialSpawn", ID, update)
hook.Add("OnEntityCreated", ID, function(ent)
    if ent:GetClass() ~= CLASS then return end
    watch()
    timer.Simple(0, function()
        for _, ply in ipairs(player.GetHumans()) do show(ent, ply, programmable()) end
    end)
end)
