-- The reload command of an RTX map pack stays off servers (ADR 0660). Each pack registers <prefix>rtx_reload on its own
-- map. Nova Defender, an anti-cheat that servers run, takes any command with x_reload in its name for a cheat's and can
-- ban the player. On another player's server the game never gets such a command of a pack, and in other multiplayer
-- games it goes as the map starts. What it does is in the spawn menu's bar, under RTX Remix, in single-player too.
-- "!" sorts before the packs' names, so this file is in place when they register.
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then return end
if SERVER then AddCSLuaFile() return end

-- Most packs start three seconds after the map and after a reload. Another reload before that would do the work twice.
local PAUSE = 5
local reloads, ready, option = {}, 0

-- The verified environment also runs tools and other add-ons. Only a pack's actual reload belongs on this menu.
local function mapReload(name, run)
    if not isstring(name) or not string.find(string.lower(name), "rtx_reload$") or not isfunction(run) then return false end
    local ok, info = pcall(debug.getinfo, run, "S")
    if not ok or not info or not isstring(info.source) then return false end
    local source = string.gsub(string.lower(info.source), "\\", "/")
    return string.find(source, "/autorun/[%w_%-]+_rtx%.lua$")
        or string.find(source, "/autorun/client/[%w_%-]+_rtx%.lua$")
        or string.find(source, "/[%w_%-]+_rtx/.+%.lua$")
end

-- Another player's server. The verified multiplayer initializer runs the packs' Lua in an environment of its own, in
-- which this library stands in for the game's: neither the game nor the server's Lua ever hears of the command.
if NATIVELOADER_VERIFIED_MULTIPLAYER then
    local commands = concommand
    concommand = setmetatable({Add = function(name, run, ...)
        if mapReload(name, run) then
            reloads[string.lower(name)] = run
            return
        end
        return commands.Add(name, run, ...)
    end}, {__index = commands})
end

-- Everywhere else the game has run the packs' Lua itself: in single-player, on the player's own server, on a server that
-- allows a player's Lua or that has the pack too.
local function collect()
    for name, run in pairs((concommand.GetTable())) do
        if mapReload(name, run) then
            -- On another player's server this is the server's copy of a pack. The player's own goes first.
            local key = string.lower(name)
            if not (NATIVELOADER_VERIFIED_MULTIPLAYER and reloads[key]) then reloads[key] = run end
            if not game.SinglePlayer() then concommand.Remove(name) end
        end
    end
end

-- While Source draws, the packs rest (ADR 0643): a reload would wake one there. A switch to Source that is asked for now
-- waits until the pack has started again. The controller in charge (client/nativeloader_renderer.lua) reads that in its
-- own table: on the server of a host with this package it is the host's copy, which shares no other global with this one.
local function reload()
    local controller, now = NativeLoaderRenderer, CurTime()
    if NativeLoaderRasterActive or now < ready then return end
    if controller then
        if now < (controller.mapReloadEnds or 0) then return end
        -- The menu stays enabled until the first frame acknowledges a pending switch.
        if controller.status then
            local active, requested = controller.status()
            if active or requested then return end
        end
    end
    ready = now + PAUSE
    if controller then controller.mapReloadEnds = ready end
    collect()
    for name, run in SortedPairs(reloads) do
        local ok, problem = pcall(run, LocalPlayer(), name, {}, "")
        if not ok then MsgN("[nativeloader] map reload " .. name .. " failed (" .. tostring(problem) .. ")") end
    end
    -- A pack may include its registration again, immediately or on the next frame.
    if not game.SinglePlayer() then
        collect()
        timer.Simple(0, collect)
    end
end

local function offer(bar)
    collect()
    bar = bar or (menubar and menubar.Control)
    if not next(reloads) or not IsValid(bar) then return end
    local menu = bar:AddOrGetMenu("RTX Remix")
    option = menu.NativeLoaderMapReload
    if not IsValid(option) then
        local L = include("nativeloader/i18n.lua").L
        option = menu:AddOption(string.format(L("Reload %s RTX"), game.GetMap()))
        menu.NativeLoaderMapReload = option
    end
    -- A rebuilt bar calls the host and guest hooks in either order. Keep the guest's copy when it has a pack.
    if option.NativeLoaderVerifiedReload and not NATIVELOADER_VERIFIED_MULTIPLAYER then return end
    option.NativeLoaderVerifiedReload = NATIVELOADER_VERIFIED_MULTIPLAYER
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
