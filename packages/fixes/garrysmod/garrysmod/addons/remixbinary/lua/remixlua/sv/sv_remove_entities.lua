-- The extra reflection view disrupts path tracing. Hide a mirror only from the player who is tracing.
local CLASS, ID = "func_reflective_glass", "RTX_ReflectiveGlass"
local withheld = setmetatable({}, { __mode = "k" }) -- mirror -> the players it is kept from
local tracing = setmetatable({}, { __mode = "k" })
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
    local localView = game.SinglePlayer() or ply:IsListenServerHost()
    local keep = (localView and not source) or (not localView and tracing[ply]) or nil
    if from[ply] == keep then return end
    ent:SetPreventTransmit(ply, keep == true)
    from[ply] = keep
end
if not game.SinglePlayer() then
    local channel = "nl_mirror_view_v1"
    util.AddNetworkString(channel)
    net.Receive(channel, function(bits, ply)
        if bits ~= 1 or not IsValid(ply) or ply:IsListenServerHost() then return end
        local active = net.ReadBool() or nil
        if tracing[ply] == active then return end
        tracing[ply] = active
        for _, ent in ipairs(ents.FindByClass(CLASS)) do show(ent, ply, false) end
    end)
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
        for _, ply in ipairs(player.GetHumans()) do
            if game.SinglePlayer() or ply:IsListenServerHost() then update(ply) end
        end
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
