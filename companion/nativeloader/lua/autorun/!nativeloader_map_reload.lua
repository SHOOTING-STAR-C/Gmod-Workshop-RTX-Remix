-- The reload command of an RTX map pack stays off servers (ADR 0660). Each pack registers <prefix>rtx_reload on its own
-- map. Nova Defender, an anti-cheat that servers run, takes any command with x_reload in its name for a cheat's and can
-- ban the player. On another player's server the game never gets such a command of a pack, and in other multiplayer
-- games it goes as the map starts. What it does is in the spawn menu's bar, under RTX Remix, in single-player too.
-- "!" sorts before the packs' names, so this file is in place when they register.
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then return end
if SERVER then AddCSLuaFile() return end

local TAKEN_FOR_CHEATS = {"x_reload"} -- parts of names, in lower case (tools/tests/test_map_reload.py)
-- Most packs start three seconds after the map and after a reload. Another reload before that would do the work twice.
local PAUSE = 5
local reloads, ready, option = {}, 0

local function takenForCheat(name)
    name = string.lower(name)
    for _, part in ipairs(TAKEN_FOR_CHEATS) do
        if string.find(name, part, 1, true) then return true end
    end
    return false
end

-- Another player's server. The verified multiplayer initializer runs the packs' Lua in an environment of its own, in
-- which this library stands in for the game's: neither the game nor the server's Lua ever hears of the command.
if NATIVELOADER_VERIFIED_MULTIPLAYER then
    local commands = concommand
    concommand = setmetatable({Add = function(name, run, ...)
        if isstring(name) and isfunction(run) and takenForCheat(name) then
            reloads[string.lower(name)] = run
            return
        end
        return commands.Add(name, run, ...)
    end}, {__index = commands})
end

-- A pack is autorun/<name>_rtx.lua and the folder <name>_rtx. Another add-on's command is not ours to take.
local function fromMapPack(run)
    local source = string.gsub(string.lower(debug.getinfo(run, "S").source), "\\", "/")
    return string.find(source, "/autorun/[%w_]+_rtx%.lua$") or string.find(source, "/[%w_]+_rtx/[^/]+%.lua$")
end

-- Everywhere else the game has run the packs' Lua itself: in single-player, on the player's own server, on a server that
-- allows a player's Lua or that has the pack too.
local function collect()
    for name, run in pairs((concommand.GetTable())) do
        if takenForCheat(name) and isfunction(run) and fromMapPack(run) then
            -- On another player's server this is the server's copy of a pack. The player's own goes first.
            if not (NATIVELOADER_VERIFIED_MULTIPLAYER and reloads[name]) then reloads[name] = run end
            if not game.SinglePlayer() then concommand.Remove(name) end
        end
    end
end

-- While Source draws, the packs rest (ADR 0643): a reload would wake one there. A switch to Source that is asked for now
-- waits until the pack has started again. The controller in charge (client/nativeloader_renderer.lua) reads that in its
-- own table: on the server of a host with this package it is the host's copy, which shares no other global with this one.
local function reload()
    if NativeLoaderRasterActive or CurTime() < ready then return end
    ready = CurTime() + PAUSE
    if NativeLoaderRenderer then NativeLoaderRenderer.mapReloadEnds = ready end
    collect()
    for name, run in SortedPairs(reloads) do run(LocalPlayer(), name, {}, "") end
end

local function offer()
    collect()
    local bar = menubar and menubar.Control
    if not next(reloads) or not IsValid(bar) then return end
    local menu = bar:AddOrGetMenu("RTX Remix")
    option = menu.NativeLoaderMapReload
    if not IsValid(option) then
        local L = include("nativeloader/i18n.lua").L
        option = menu:AddOption(string.format(L("Reload %s RTX"), game.GetMap()))
        menu.NativeLoaderMapReload = option
    end
    option.DoClick = reload
    option:SetEnabled(not NativeLoaderRasterActive)
end

hook.Add("PopulateMenuBar", "NativeLoaderMapReload", offer)
-- On another player's server the bar is older than this file. A frame later, because a pack may register in this event.
hook.Add("InitPostEntity", "NativeLoaderMapReload", function()
    ready = CurTime() + PAUSE
    timer.Simple(0, offer)
end)
hook.Add("NativeLoaderRendererChanged", "NativeLoaderMapReload", function(rtx)
    if IsValid(option) then option:SetEnabled(rtx) end
end)
