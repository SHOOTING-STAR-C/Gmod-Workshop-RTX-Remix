-- The map packs' reload command (ADR 0660): the shipped companion file and packs like the published ones, in
-- single-player, on the player's own server and on another player's, where the real loader/client/bootstrap.lua runs
-- them. A stand-in for Nova Defender watches concommand.Add and reads concommand.GetTable.
-- luajit map_reload_harness.lua <!nativeloader_map_reload.lua> <bootstrap.lua> <scenario> [name,name,...]
local shipped, bootstrap, scenario, published = arg[1], arg[2], arg[3], arg[4]
assert(shipped and bootstrap and scenario, "usage: map_reload_harness.lua <companion file> <bootstrap> <scenario> [names]")
local function eq(a, b, why) if a ~= b then error((why or "") .. ": " .. tostring(a) .. " ~= " .. tostring(b), 2) end end
local function read(path) local f = assert(io.open(path, "rb")) local text = f:read("*a") f:close() return text end
local function sorted(t) local keys = {} for key in pairs(t) do keys[#keys + 1] = key end table.sort(keys) return keys end

local remote = scenario:match("^remote") ~= nil or scenario:match("^guest") ~= nil
local single = scenario:match("^single") ~= nil
CLIENT, SERVER, CLIENT_DLL = true, false, true
GAMEMODE = {}
local map = "gm_test"
game = {SinglePlayer = function() return single end, GetMap = function() return map end}
function isstring(v) return type(v) == "string" end
function isfunction(v) return type(v) == "function" end
function IsValid(v) return type(v) == "table" and v.valid ~= false end
function SortedPairs(t)
    local keys, i = sorted(t), 0
    return function() i = i + 1 if keys[i] ~= nil then return keys[i], t[keys[i]] end end
end
local me = {valid = true, IsListenServerHost = function() return not remote end}
function LocalPlayer() return me end
local now = 100
function CurTime() return now end
local function wait(seconds) now = now + seconds end
local frame = {}
timer = {Simple = function(delay, fn) if delay == 0 then frame[#frame + 1] = fn end end}
local function nextFrame() local due = frame frame = {} for _, fn in ipairs(due) do fn() end end
local messages = {}
function MsgN(text) messages[#messages + 1] = tostring(text) end
function GetConVar() end
function ConVarExists() return false end
local rtx = scenario ~= "rtx_off"
function NativeLoaderRTXStart() return rtx end

-- GMod's own hook and command libraries, as far as these files use them. A hook that returns something ends the event.
local hooks = {}
hook = {
    GetTable = function() return hooks end,
    Add = function(event, id, fn) hooks[event] = hooks[event] or {} hooks[event][id] = fn end,
    Remove = function(event, id) if hooks[event] then hooks[event][id] = nil end end,
    Call = function(event, _, ...)
        for _, id in ipairs(sorted(hooks[event] or {})) do
            local answer = hooks[event][id](...)
            if answer ~= nil then return answer end
        end
    end,
}
function hook.Run(event, ...) return hook.Call(event, nil, ...) end
local commands, completes, helps, flags = {}, {}, {}, {}
concommand = {
    GetTable = function() return commands, completes end,
    Add = function(name, run, complete, help, flag)
        assert(type(run) == "function", "the game refuses a command without a function")
        name = name:lower()
        commands[name], completes[name], helps[name], flags[name] = run, complete, help, flag
    end,
    Remove = function(name) commands[name:lower()], completes[name:lower()] = nil, nil end,
}
-- Nova Defender 1.12.0: every registration passes its function, and it looks through the table now and then.
local heard, plainAdd = {}, concommand.Add
concommand.Add = function(name, ...) heard[name:lower()] = true return plainAdd(name, ...) end
local function nova()
    local bad = {}
    for _, name in ipairs(sorted(commands)) do if name:find("x_reload") then bad[#bad + 1] = name end end
    return table.concat(bad, ",")
end
local function heardBad()
    for name in pairs(heard) do if name:find("x_reload") then return name end end
end

-- The spawn menu's bar: menus by their label, options in order. The game's own menus are filled last.
local function newBar()
    local bar = {valid = true, Menus = {}}
    function bar:AddOrGetMenu(label)
        local menu = self.Menus[label]
        if not menu then
            menu = {options = {}}
            function menu:AddOption(text, fn)
                local option = {valid = true, text = text, DoClick = fn, enabled = true}
                function option:SetEnabled(on) self.enabled = on == true end
                self.options[#self.options + 1] = option
                return option
            end
            self.Menus[label] = menu
        end
        return menu
    end
    return bar
end
menubar = {}
hook.Add("PopulateMenuBar", "~the game's own menus", function(bar) bar.complete = true end)
local function buildBar()
    menubar.Control = newBar()
    hook.Run("PopulateMenuBar", menubar.Control)
    eq(menubar.Control.complete, true, "the game's own menus are in the bar too")
end
local ENTRY = "in the player's language: Reload gm_test RTX"
local function entry()
    local menu = menubar.Control and menubar.Control.Menus["RTX Remix"]
    if not menu then return end
    eq(#menu.options, 1, "one entry")
    return menu.options[1]
end
local function click() entry().DoClick() end

-- A pack as most of the published ones are: its autorun registers the command on its own map, its script more of them.
RUN = {starts = 0, stops = 0, serverStarts = 0, serverStops = 0, controller = {}} -- a table: the initializer gives the packs globals of their own
local function ran() return RUN.starts .. "/" .. RUN.stops end
local PACK = [=[
if game.GetMap() ~= "gm_test" then return end
TESTRTX = TESTRTX or {}
local function boot() RUN.starts = RUN.starts + 1 include("gm_test_rtx/cl_main.lua") end
hook.Add("InitPostEntity", "TESTRTX_Boot", boot)
concommand.Add("testrtx_reload", function(ply, name, args, text)
    RUN.args = {ply, name, args, text}
    RUN.stops = RUN.stops + 1
    boot()
end)
]=]
local MAIN = [=[
concommand.Add("testrtx_lights", function() end, function() end, "help", 32)
RUN.library = concommand
]=]
-- The copy of it that a server sent.
local SENT = PACK:gsub("RUN%.starts", "RUN.serverStarts"):gsub("RUN%.stops", "RUN.serverStops")
-- One like Cathedral of Mercury and Korolevskiy Theater: a runtime in the pack's own folder registers it.
local HALL = [=[include("gm_hall_rtx/runtime.lua")("hall_rtx")]=]
local RUNTIME = [=[
return function(prefix)
    RUN.starts = RUN.starts + 1
    concommand.Add(prefix .. "_reload", function() RUN.stops = RUN.stops + 1 RUN.starts = RUN.starts + 1 end)
end
]=]
-- One that registers in InitPostEntity, as late as the others start.
local LATE = [=[
hook.Add("InitPostEntity", "LATERTX_Boot", function()
    concommand.Add("latertx_reload", function() RUN.stops = RUN.stops + 1 end)
end)
]=]
-- A second pack of the same map, which registers its command twice, spelt in two ways.
local PACK2 = PACK:gsub("testrtx_reload", "SecondRTX_Reload"):gsub("TESTRTX", "SECONDRTX") .. [=[
concommand.Add("secondrtx_reload", function() RUN.stops = RUN.stops + 1 boot() end)
]=]
-- Another add-on with such a name, which is none of ours, and a command of the RTX package's own.
local OTHER = [=[concommand.Add("fox_reload", function() end)]=]
-- The package's renderer controller stands aside when the host's is there, and is the player's own table otherwise.
local WATER = [=[
concommand.Add("rtx_water_reload", function() end)
if not NativeLoaderRenderer then NativeLoaderRenderer = RUN.controller end
]=]
local I18N = [=[return {L = function(text) return "in the player's language: " .. text end}]=]

local function load(text, chunk) return assert(loadstring(text, chunk)) end
-- Single-player, a listen server or sv_allowcslua 1: the game runs every add-on's autoruns by name.
local FILES = {["nativeloader/i18n.lua"] = I18N, ["gm_test_rtx/cl_main.lua"] = MAIN, ["gm_hall_rtx/runtime.lua"] = RUNTIME}
local COMPANION = {"@addons/nativeloader/lua/autorun/!nativeloader_map_reload.lua", read(shipped)}
local function includes(files) return function(path) return load(assert(files[path], "no " .. path), "@addons/x/lua/" .. path)() end end
local function gameLoads(files)
    files["!nativeloader_map_reload.lua"] = COMPANION
    include = includes(FILES)
    for _, name in ipairs(sorted(files)) do load(files[name][2], files[name][1])() end
    buildBar()
    hook.Run("InitPostEntity")
    nextFrame()
end
local function ownFiles()
    return {["gm_test_rtx.lua"] = {"@addons/gm_test_rtx/lua/autorun/gm_test_rtx.lua", PACK},
        ["fox.lua"] = {"@lua/autorun/fox.lua", OTHER}}
end

-- Another player's server: the real initializer runs the verified packages' files. `sent`: what the server sent itself.
local finished
local function serverRuns(scripts, sent)
    scripts["nativeloader/autorun/!nativeloader_map_reload.lua"] = read(shipped)
    scripts["nativeloader/nativeloader/i18n.lua"] = I18N
    scripts["rtx_water/autorun/rtx_water.lua"] = WATER
    CompileString = function(text, name) local fn, why = loadstring(text, name) return fn or why end
    include = includes(sent or {})
    net, util, file = {}, {NetworkStringToID = function() return 0 end}, {}
    __NATIVELOADER_CLIENT_API = {
        identity = "test", private_hooks_probe = true, carrier_probe = true, -- as the client module sets them
        list = function() return sorted(scripts) end,
        read = function(key) return scripts[key] end,
        mark_convar = function() end,
        finish = function(loaded, errors, reason, payload) finished = {loaded, errors, reason, payload} end,
    }
    load(read(bootstrap), "@bootstrap")()
    eq(finished[2], 0, table.concat(finished[4] and finished[4].errors or {}, "; "))
    nextFrame()
    assert(commands.rtx_water_reload, "a command of the package that only ends alike is the game's")
end
local function pack() return {["gm-test-rtx/autorun/gm_test_rtx.lua"] = PACK, ["gm-test-rtx/gm_test_rtx/cl_main.lua"] = MAIN} end

if scenario == "single" then
    NativeLoaderRenderer = RUN.controller
    gameLoads(ownFiles())
    eq(nova(), "fox_reload,testrtx_reload", "the commands stay in single-player")
    eq(entry().text, ENTRY, "the entry's text")
    click()
    eq(ran(), "1/0", "a click while the pack starts with the map does nothing")
    wait(5)
    click()
    eq(ran(), "2/1", "the entry reloads the pack")
    eq(RUN.args[1], me) eq(RUN.args[2], "testrtx_reload") eq(#RUN.args[3], 0) eq(RUN.args[4], "")
    eq(RUN.controller.mapReloadEnds, now + 5, "the renderer switch is told how long the pack may take")
    commands.testrtx_reload = load("RUN.starts = RUN.starts + 10", "@addons/gm_test_rtx/lua/autorun/gm_test_rtx.lua")
    wait(5)
    click()
    eq(ran(), "12/1", "a pack whose file was loaded again is reloaded with its new code")
elseif scenario == "own_server" then
    gameLoads(ownFiles())
    eq(nova(), "fox_reload", "only the pack's command leaves the table, another add-on's is not ours")
    assert(commands.testrtx_lights, "the pack's other commands stay")
    wait(5)
    click()
    eq(ran(), "2/1", "the entry reloads the pack")
    eq(nova(), "fox_reload", "only the unrelated command remains after a click")
    buildBar()
    eq(entry().text, ENTRY, "a spawn menu that was built again has the entry")
elseif scenario == "own_server_again" then
    local recurring = [=[
        local function deferred() RUN.stops = RUN.stops + 10 end
        local function immediate() RUN.stops = RUN.stops + 1 end
        concommand.Add("againrtx_reload", function()
            concommand.Add("againrtx_reload", immediate)
            timer.Simple(0, function() concommand.Add("againrtx_reload", deferred) end)
            error("broken pack")
        end)
    ]=]
    gameLoads({["gm_again_rtx.lua"] = {"@lua/autorun/gm_again_rtx.lua", recurring},
               ["gm_test_rtx.lua"] = {"@lua/autorun/gm_test_rtx.lua", PACK}})
    wait(5)
    click()
    eq(nova(), "", "a failed reload left a new command behind")
    eq(ran(), "2/1", "another pack still reloads after the failure")
    assert(table.concat(messages, " "):find("broken pack", 1, true), "the failed reload was not reported")
    nextFrame()
    eq(nova(), "", "a deferred registration survived the next frame")
    wait(5)
    click()
    eq(ran(), "3/12", "the menu keeps the most recent callback")
elseif scenario == "own_server_paths" or scenario == "remote_paths" then
    local autorun = [=[concommand.Add("one_rtx_reload", function() RUN.stops = RUN.stops + 1 end)]=]
    local nested = [=[concommand.Add("two_rtx_reload", function() RUN.stops = RUN.stops + 10 end)]=]
    if remote then
        buildBar()
        serverRuns({["one/autorun/client/gm-test_rtx.lua"] = autorun,
                    ["two/autorun/two_rtx.lua"] = 'include("two-test_rtx/client/menu/entry.lua")',
                    ["two/two-test_rtx/client/menu/entry.lua"] = nested})
    else
        gameLoads({["one.lua"] = {"@lua/autorun/client/gm-test_rtx.lua", autorun},
                   ["two.lua"] = {"@lua/two-test_rtx/client/menu/entry.lua", nested}})
    end
    eq(nova(), "", "the client autorun and the nested file are both pack scripts")
    wait(5)
    click()
    eq(RUN.stops, 11)
elseif scenario == "own_server_bar" then
    gameLoads(ownFiles())
    local old, bar = menubar.Control, newBar()
    hook.Run("PopulateMenuBar", bar)
    assert(bar.Menus["RTX Remix"] and bar.Menus["RTX Remix"] ~= old.Menus["RTX Remix"], "ignored the supplied bar")
    local get = debug.getinfo
    debug.getinfo = function() return nil end
    concommand.Add("strayrtx_reload", function() error("unknown origin") end)
    hook.Run("PopulateMenuBar", bar)
    debug.getinfo = get
    assert(commands.strayrtx_reload, "a missing origin must be left alone")
elseif scenario == "single_folder" or scenario == "own_server_folder" then
    gameLoads({["gm_hall_rtx.lua"] = {"@addons/gm_hall_rtx/lua/autorun/gm_hall_rtx.lua", HALL}})
    eq(nova(), single and "hall_rtx_reload" or "", "a pack whose own folder registers the command")
    wait(5)
    click()
    eq(ran(), "2/1")
    nextFrame()
    eq(nova(), single and "hall_rtx_reload" or "", "command ownership after the reload")
elseif scenario == "remote_folder" then
    buildBar()
    serverRuns({["gm-hall-rtx/autorun/gm_hall_rtx.lua"] = HALL, ["gm-hall-rtx/gm_hall_rtx/runtime.lua"] = RUNTIME})
    eq(nova(), "") eq(heardBad(), nil)
    wait(5)
    click()
    eq(ran(), "2/1")
elseif scenario == "guest" then
    -- The host has the package and the pack, and sent both. The guest's own copies of them come later.
    local files = ownFiles()
    files["gm_test_rtx.lua"][2] = SENT
    NativeLoaderRenderer = {} -- the host's controller, which stays in charge
    gameLoads(files)
    serverRuns(pack(), FILES)
    eq(nova(), "fox_reload", "neither the host's nor the guest's copy is in the table")
    eq(ran(), "1/0") eq(RUN.serverStarts, 1, "both copies of the pack started")
    wait(5)
    click()
    eq(ran(), "2/1", "the entry reloads the guest's own copy") eq(RUN.serverStops, 0, "alone")
    eq(NativeLoaderRenderer.mapReloadEnds, now + 5, "the host's renderer switch is told how long the pack may take")
    eq(RUN.controller.mapReloadEnds, nil)
    buildBar()
    click()
    eq(RUN.stops + RUN.serverStops, 1, "rebuilding the bar cannot shorten the reload delay")
    wait(5)
    click()
    eq(RUN.stops, 2, "the rebuilt bar still reloads the guest's pack")
    eq(RUN.serverStops, 0, "the host's copy stays put")
elseif scenario == "guest_of_a_pack" or scenario == "guest_with_the_pack" then
    -- A server that has the pack alone sent and ran it before the verified files.
    local own = scenario == "guest_with_the_pack"
    load(SENT, "@lua/autorun/gm_test_rtx.lua")()
    eq(nova(), "testrtx_reload", "the server's own copy registers it")
    buildBar()
    serverRuns(own and pack() or {}, FILES)
    eq(nova(), "", "it leaves the table once the package runs")
    eq(entry().text, ENTRY)
    wait(5)
    click()
    eq(ran(), own and "2/1" or "0/0", "the player's own copy is the one that is reloaded")
    eq(RUN.serverStops, own and 0 or 1, "and the server's where there is no other")
elseif scenario == "remote" then
    buildBar()
    local library = concommand
    serverRuns(pack())
    eq(nova(), "", "nothing for the anti-cheat in the table")
    eq(heardBad(), nil, "nothing for the anti-cheat in the calls")
    assert(commands.testrtx_lights and completes.testrtx_lights, "the pack's other commands are the game's")
    eq(helps.testrtx_lights, "help", "whole") eq(flags.testrtx_lights, 32, "whole")
    eq(concommand, library, "the game's library is untouched")
    assert(RUN.library and RUN.library ~= library, "the packs have a library of their own")
    eq(rawget(_G, "TESTRTX"), nil, "and globals of their own")
    local later = {}
    concommand.Add = function(name) later[name] = true end
    RUN.library.Add("testrtx_sun", function() end)
    RUN.library.Add("TESTRTX_RELOAD", load("RUN.stops = RUN.stops + 1 RUN.starts = RUN.starts + 1",
        "@lua/autorun/gm_test_rtx.lua"))
    eq(table.concat(sorted(later), ","), "testrtx_sun", "a function that the server puts in place later gets the rest, too")
    eq(entry().text, ENTRY, "the entry is added to the bar that is there")
    click()
    eq(ran(), "1/0", "a click while the pack starts with the map does nothing")
    wait(5)
    click()
    eq(ran(), "2/1", "the entry reloads the pack, once for one name")
    eq(RUN.controller.mapReloadEnds, now + 5, "the package's renderer switch is told how long the pack may take")
    eq(rawget(_G, "NativeLoaderRenderer"), nil)
    click()
    wait(4.9)
    click()
    eq(ran(), "2/1", "a second click within five seconds does nothing")
    wait(0.1)
    click()
    eq(ran(), "3/2", "later it reloads again")
    buildBar()
    click()
    wait(5)
    click()
    eq(ran(), "4/3", "a spawn menu that the server built again has the entry")
elseif scenario == "remote_unrelated" then
    buildBar()
    serverRuns({
        ["tools/autorun/tools.lua"] = OTHER .. [[
            concommand.Add("toolrtx_reload", function() error("not a map pack") end)
        ]],
        ["pack/autorun/example_rtx.lua"] = [[
            concommand.Add("examplertx_reload_settings", function() error("not a map reload") end)
        ]],
    })
    assert(commands.fox_reload and commands.toolrtx_reload and commands.examplertx_reload_settings,
        "unrelated callbacks belong to their add-ons")
    eq(entry(), nil, "no menu entry for a command that only looks like a pack's")
elseif scenario == "remote_two_packs" then
    buildBar()
    local scripts = pack()
    scripts["second-rtx/autorun/second_rtx.lua"] = PACK2
    serverRuns(scripts)
    eq(nova(), "") eq(heardBad(), nil, "in any spelling")
    wait(5)
    click()
    eq(ran(), "4/2", "one entry reloads every pack of this map once")
elseif scenario == "own_server_late" or scenario == "remote_late" then
    if remote then
        buildBar()
        serverRuns({["late-rtx/autorun/late_rtx.lua"] = LATE})
        eq(heardBad(), nil)
    else
        gameLoads({["late_rtx.lua"] = {"@addons/late_rtx/lua/autorun/late_rtx.lua", LATE}})
    end
    eq(nova(), "", "a pack that registers in InitPostEntity")
    wait(5)
    click()
    eq(ran(), "0/1")
elseif scenario == "remote_other_map" then
    map = "gm_other"
    buildBar()
    serverRuns(pack())
    eq(nova(), "")
    eq(next(menubar.Control.Menus), nil, "no menu without a pack")
    hook.Run("NativeLoaderRendererChanged", false)
    hook.Run("NativeLoaderRendererChanged", true)
elseif scenario == "remote_no_spawn_menu" then
    serverRuns(pack())
    eq(nova(), "")
    eq(heardBad(), nil, "a game mode without a spawn menu")
elseif scenario == "remote_names" then
    -- Every name the published packs register.
    buildBar()
    local lines, count = {}, 0
    for name in published:gmatch("[^,]+") do
        lines[#lines + 1] = ("concommand.Add(%q, function() COUNT = (COUNT or 0) + 1 end)"):format(name)
        count = count + 1
    end
    lines[#lines + 1] = "concommand.Add('testrtx_count', function(_, _, args) args.count = COUNT end)"
    serverRuns({["names/autorun/names_rtx.lua"] = table.concat(lines, "\n")})
    eq(nova(), "") eq(heardBad(), nil)
    wait(5)
    click()
    local answer = {}
    commands.testrtx_count(nil, nil, answer)
    eq(answer.count, count, "each of them runs from the entry")
elseif scenario == "source" or scenario == "remote_source" then
    NativeLoaderRasterActive = true
    if remote then buildBar() serverRuns(pack()) else gameLoads(ownFiles()) end
    wait(5)
    eq(entry().enabled, false, "the packs rest while Source draws")
    click()
    eq(ran(), "1/0", "a click does nothing there")
    NativeLoaderRasterActive = false
    hook.Run("NativeLoaderRendererChanged", true)
    eq(entry().enabled, true)
    click()
    eq(ran(), "2/1", "with path tracing back it works")
    NativeLoaderRasterActive = true
    hook.Run("NativeLoaderRendererChanged", false)
    eq(entry().enabled, false)
elseif scenario == "rtx_off" then
    gameLoads(ownFiles())
    eq(nova(), "fox_reload,testrtx_reload", "nothing of the package's runs without RTX")
    eq(next(menubar.Control.Menus), nil)
elseif scenario == "server_realm" then
    CLIENT, SERVER, hooks = false, true, {}
    local sent = 0
    AddCSLuaFile = function() sent = sent + 1 end
    load(COMPANION[2], COMPANION[1])()
    eq(sent, 1)
    eq(next(hooks), nil, "the server realm only sends the file")
else
    error("unknown scenario " .. scenario)
end
print("PASS " .. scenario)
