-- Single-player Construct. Read the actual solver and ask poc_session.py for
-- matching pictures. An impulse here calls neither the spray nor wake helpers.
local water, core, guard = RTXWater, RTXWaterNative, nlengineguard
local cv = GetConVar("nativeloader_rtx")
if not game.SinglePlayer() or game.GetMap() ~= "gm_construct" or not cv or
    not water or not core or not guard or ScrW() ~= 1280 or ScrH() ~= 720 then
    print("NL_WATER_FAIL expected single-player Construct, native water and 1280x720")
    print("NL_SHOT_DONE")
    return
end

local start = cv:GetBool()
local plane, tracked
local target = Vector(-512, 3726, -160)
local eye = Vector(-512, 3459, -54)
local view = { origin = eye, angles = (target - eye):Angle(), fov = 67 }
local function finish(problem)
    concommand.Remove("nl_shot_taken")
    hook.Remove("CalcView", "NL.WaterProbe")
    if problem then
        if cv:GetBool() ~= start then cv:SetBool(start) end
        print("NL_WATER_FAIL " .. tostring(problem))
    else
        print("NL_WATER_PASS")
    end
    print("NL_SHOT_DONE")
end

local function selectSource(source)
    if cv:GetBool() == source then cv:SetBool(not source) end
end

local function setup()
    assert(water.running and water.Ripples.native, "native water is disabled")
    plane = assert(water.Surface.PlaneAt(target.x, target.y, -170, -150), "no lake plane")
    tracked = water.Ripples.tracked
    if gui.IsGameUIVisible() then gui.HideGameUI() end
    hook.Add("CalcView", "NL.WaterProbe", function() return view end)
    selectSource(true)
end

local function pulse(x)
    water.Ripples.Wake(6)
    water.Ripples.Stir()
    core.AddImpulse(plane.index, target.x + x, target.y, 18, 23)
end

local function sample(name, source, x)
    local active, requested = guard.RasterV1()
    local programmable, sm3 = guard.SourceShadersV1()
    assert(active == source and active == requested and cv:GetBool() ~= active, name .. " renderer")
    assert(programmable == source and sm3 == source, name .. " shader pair")
    assert(water.running and water.Ripples.native and (water.source == true) == source and
        water.Ripples.tracked == tracked and plane == water.Surface.PlaneAt(target.x, target.y, -170, -150),
        name .. " simulation changed")
    local xy, heights = {}, {}
    for j = -9, 9 do
        for i = -9, 9 do
            xy[#xy + 1] = target.x + (x or 0) + i * 5
            xy[#xy + 1] = target.y + j * 5
        end
    end
    assert(core.Heights(plane.index, xy, heights) == 361 and #heights == 361, name .. " samples")
    local low, high = math.huge, -math.huge
    for _, value in ipairs(heights) do
        low, high = math.min(low, value), math.max(high, value)
    end
    print("NL_WATER " .. util.TableToJSON({ name = name, source = source, span = high - low }))
    if x then assert(high - low > 1, name .. " no response") end
end

-- Each step starts after the previous screenshot has been acknowledged.
local steps = {
    { "baseline", true, 5, setup },
    { "reference", true, 0.25 },
    { "left", true, 0.17, pulse, -72 },
    { "leftRings", true, 0.2 },
    { "quiet", true, 5 },
    { "right", true, 0.17, pulse, 72 },
    { "rightRings", true, 0.2 },
    { "traced", false, 5, function() selectSource(false) end },
    { "tracedPulse", false, 0.17, pulse, -72 },
    { "returned", true, 5, function() selectSource(true) end },
    { "again", true, 0.17, pulse, -72 },
    { "againRings", true, 0.2 },
    { "finish", false, 5, function() selectSource(false) end },
}
local index = 0
local function advance()
    index = index + 1
    local step = steps[index]
    if not step then finish() return end
    local name, source, delay, action, x = unpack(step)
    if action then
        local ok, problem = pcall(action, x)
        if not ok then finish(problem) return end
    end
    timer.Simple(delay, function()
        local ok, problem = pcall(sample, name, source, x)
        if not ok then finish(problem) return end
        print("NL_SHOT " .. name)
    end)
end
concommand.Add("nl_shot_taken", advance)
timer.Simple(2, advance)
