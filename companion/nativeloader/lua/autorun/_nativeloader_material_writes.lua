-- A renderer switch makes every material anew, from its file or from the values it was created with. What Lua wrote on it
-- since then is gone: a weapon scope's or a text screen's texture, a tint, a remaster's textures. The render guard
-- reports each write, the last one of each value is kept here, and the switch writes them again (ADR 0633).
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then return end
if not CLIENT or not NativeLoaderRenderGuard or NativeLoaderRenderGuard.MaterialWritten then return end
if not nlengineguard or type(nlengineguard.SourceShadersV1) ~= "function" then return end
local guard = NativeLoaderRenderGuard
local meta = FindMetaTable("IMaterial")
if not meta or not guard.MaterialWriters then return end
local writers = guard.MaterialWriters -- the setters below the guard's own checks
local getName, getInt = meta.GetName, meta.GetInt
local band, bor, bnot, bxor = bit.band, bit.bor, bit.bnot, bit.bxor
-- The shader sets bits of these numbers itself, and each family sets others: only the bits that Lua changed come back.
local BITS = {["$flags"] = true, ["$flags2"] = true, ["$flags_defined"] = true, ["$flags_defined2"] = true}
-- A script may use one vector or matrix for many materials, so these are kept as copies. Everything else is a value, or
-- an object that stands for itself (a texture).
local COPIED = {SetVector = {is = isvector, new = Vector}, SetMatrix = {is = ismatrix, new = Matrix}}
-- Two sets of values. Files made for path tracing (the RTX fixes and their patches of other add-ons, the water, map
-- remasters) write what Source must not show, such as the textures that stand for Remix's; the values of all others
-- belong to both renderers. One of the fixes is left out: it paints a texture for each solid colour, and paints and
-- binds them all again after every return. With one of them in place already it would not see what it has to paint.
local PAINTED = "cl_fix_solid_color_materials.lua"
local byObject = setmetatable({}, {__mode = "k"}) -- a material can have several objects in Lua
local byName, count, order = {}, 0, 0
local LIMIT = 16384
local lower = {}
local files = {}
local function setOf(source)
    local known = files[source]
    if known == nil then
        if source:find(PAINTED, 1, true) then
            known = false
        else
            local traced = source:find("rtx", 1, true) or source:find("remix", 1, true) or source:find("lua/patcher/", 1, true)
            -- (the Advanced Material Editor names some of its files after Remix, and they too edit for both)
            known = traced and not source:find("lua/advmat/", 1, true) and "traced" or "any"
        end
        files[source] = known
    end
    return known
end
local function record(mat)
    local ok, name = pcall(getName, mat)
    if not ok or type(name) ~= "string" or name == "" then return end
    local known = byName[name]
    if not known then
        if count >= LIMIT then return end
        known = {mat = mat, any = {}}
        byName[name], count = known, count + 1
    end
    byObject[mat] = known
    return known
end
-- Called for every write that the guard lets through, before it. `key` is nil for a method without one.
function guard.MaterialWritten(mat, method, source, key, a, b, c, d)
    local which = setOf(source or "")
    if not which then return end
    local known = byObject[mat] or record(mat)
    if not known then return end
    local slot = method
    if type(key) == "string" and method ~= "SetShader" and method ~= "SetDynamicImage" and method ~= "SetShaderAndParams" then
        slot = lower[key]
        if not slot then slot = key:lower() lower[key] = slot end
    end
    local set = known[which]
    if not set then set = {} known[which] = set end
    local write = set[slot]
    if not write then write = {} set[slot] = write end
    if BITS[slot] and method == "SetInt" and type(a) == "number" then
        write.bits = bor(write.bits or 0, bxor(getInt(mat, key) or 0, a))
    end
    local copied = COPIED[method]
    if copied and copied.is(a) then
        if write.method ~= method or not write.copy then write.copy = copied.new() end
        write.copy:Set(a)
        a = write.copy
    end
    order = order + 1
    write.order, write.method, write.key, write.a, write.b, write.c, write.d = order, method, key, a, b, c, d
end
local function byOrder(x, y) return x.order < y.order end
-- `traced`: whether the fixed materials of path tracing were made, or Source's. Returns the number of materials.
function guard.ReplayMaterials(traced)
    local written, failed = 0, 0
    for _, known in pairs(byName) do
        local list, own = {}, traced and known.traced
        for slot, write in pairs(known.any) do
            local other = own and own[slot]
            if not other or write.bits or other.order < write.order then list[#list + 1] = write end
        end
        if own then
            for slot, write in pairs(own) do
                local other = known.any[slot]
                if not other or write.bits or other.order < write.order then list[#list + 1] = write end
            end
        end
        if #list > 0 then
            -- In the order they were made: a flag may be written after the texture that needs it.
            if #list > 1 then table.sort(list, byOrder) end
            for i = 1, #list do
                local write = list[i]
                local call, a, bits = writers[write.method], write.a, write.bits
                if bits then
                    local ok, now = pcall(getInt, known.mat, write.key)
                    a = bor(band(ok and now or 0, bnot(bits)), band(a, bits))
                end
                if not call or not pcall(call, known.mat, write.key, a, write.b, write.c, write.d) then failed = failed + 1 end
            end
            written = written + 1
        end
    end
    guard.materialWrites = {materials = count, replayed = written, failed = failed}
    return written, failed
end
