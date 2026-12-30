-- Regression for the RTX fixes' Utilities > RTX Remix pages (ADR 0212, 0213), without a game: the ToPBR page says
-- what it does next to Imported game PBR and has no switch that does nothing; the Auto-Categorization page's World
-- Geometry help names what it covers and the player's own rtx.conf choices.
-- ADR 0329: the pages and the light updater's switch on the public branch too, where BRANCH says "unknown".
-- Usage: luajit tools/tests/rtx_settings_harness.lua <cl_rtx_settings.lua>
local path = assert(arg[1], "usage: rtx_settings_harness.lua <cl_rtx_settings.lua>")
BRANCH, CLIENT = "x86-64", true
file = {Exists = function() return false end}
function CreateClientConVar() return {GetBool = function() return true end} end
function GetConVar() return {GetBool = function() return false end, GetInt = function() return 0 end} end
local commands = {}
function RunConsoleCommand(name, value) commands[#commands + 1] = {name, value} end
function Color(...) return {...} end
cvars = {AddChangeCallback = function() end}
local pages, hooks = {}, {}
hook = {Add = function(event, name, fn) hooks[name] = fn end}
spawnmenu = {AddToolMenuOption = function(tab, category, id, title, _, _, build)
    assert(tab == "Utilities" and category == "RTX Remix")
    pages[id] = {title = title, build = build}
end}
dofile(path)
for _, fn in pairs(hooks) do if type(fn) == "function" then pcall(fn) end end

local function Build(id)
    local page = assert(pages[id], id)
    local items = {}
    local panel = {}
    function panel:ClearControls() end
    function panel:CheckBox(label, convar) local w = {SetEnabled = function() end} items[#items + 1] = {kind = "check", label = label, convar = convar} return w end
    function panel:ControlHelp(text) items[#items + 1] = {kind = "help", text = text} end
    function panel:Help(text) items[#items + 1] = {kind = "help", text = text} end
    function panel:Button(label) local w = {SetEnabled = function() end} items[#items + 1] = {kind = "button", label = label} return w end
    function panel:NumSlider(label, convar) items[#items + 1] = {kind = "slider", label = label, convar = convar} return {SetEnabled = function() end} end
    function panel:ComboBox(label, convar)
        local combo = {kind = "combo", label = label, convar = convar, choices = {}}
        function combo:SetSortItems(sort) self.sorted = sort end
        function combo:AddChoice(text, data) self.choices[#self.choices + 1] = {text = text, data = data} end
        function combo:ChooseOptionID(index) self.chosen = index end
        items[#items + 1] = combo
        return combo
    end
    page.build(panel)
    return page.title, items
end
local function Has(items, kind, field, text)
    for _, item in ipairs(items) do if item.kind == kind and item[field] and item[field]:find(text, 1, true) then return item end end
end

-- The surface materials page itself runs in surface_driver_harness.lua.
assert(pages.RTX_Client_ToPBR.title == "Surface materials (PBR)", pages.RTX_Client_ToPBR.title)

local title, items
title, items = Build("RTX_Client_AutoCategorization")
assert(title == "Auto-Categorization", title)
local world = assert(Has(items, "check", "label", "World Geometry"))
assert(world.convar == "rtx_auto_categorize_world")
assert(Has(items, "help", "text", "walls, floors, ceilings, displacements and static props"))
assert(Has(items, "help", "text", "save to rtx.conf is never put back in it"))
-- The x86-64 beta: no light updater command at all.
for _, command in ipairs(commands) do assert(command[1] ~= "rtx_lightupdater", "x86-64: rtx_lightupdater left alone") end

-- The public branch (ADR 0329): BRANCH is "unknown" in its 64-bit game. The pages are there, and a saved
-- rtx_lightupdater 1, which earlier packages forced there at every start, goes back to 0 once.
local function PublicBranch(updaters, done)
    BRANCH, pages, hooks, commands = "unknown", {}, {}, {}
    function CreateClientConVar(name)
        if name == "rtx_lightupdater_branch_reset" then return {GetBool = function() return done end} end
        return {GetBool = function() return true end}
    end
    function GetConVar(name)
        if name == "rtx_lightupdater" then return {GetBool = function() return updaters end} end
        return {GetBool = function() return false end, GetInt = function() return 0 end}
    end
    dofile(path)
    for _, fn in pairs(hooks) do if type(fn) == "function" then pcall(fn) end end
    assert(pages.RTX_Client_ToPBR and pages.RTX_Client_AutoCategorization and pages.RTX_Client_BaseOptions,
        "the public branch keeps the 64-bit pages")
    local sent = {}
    for _, command in ipairs(commands) do
        if command[1]:find("^rtx_lightupdater") then sent[#sent + 1] = command[1] .. "=" .. command[2] end
    end
    return table.concat(sent, " ")
end
local sent = PublicBranch(true, false)
assert(sent == "rtx_lightupdater=0 rtx_lightupdater_branch_reset=1", sent)
sent = PublicBranch(false, false)
assert(sent == "rtx_lightupdater_branch_reset=1", sent)
sent = PublicBranch(true, true)
assert(sent == "", "after the reset the player's choice stays: " .. sent)
io.write("PASS RTX settings pages: the surface materials page is registered; World Geometry help and the rtx.conf rule; on the public branch the pages, and the forced light updaters reset once\n")
