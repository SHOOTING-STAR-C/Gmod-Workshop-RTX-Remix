-- The render guard's part in a change of renderer, for the harnesses of scripts that change materials: it stands in front
-- of every IMaterial setter and tells the companion's _nativeloader_material_writes.lua, the real one here, which file set
-- what. A harness wraps its stand-ins' setters with it. See the adjacent .md.
local here = debug.getinfo(1, "S").source:match("^@(.*)[/\\]") or "."
local double, setters = {}, {}
local IMaterial = { GetName = function(m) return m:GetName() end, GetInt = function(m, key) return m.GetInt and m:GetInt(key) end }
local findMetaTable = FindMetaTable
function FindMetaTable(name)
    if name == "IMaterial" then return IMaterial end
    return findMetaTable and findMetaTable(name)
end
isvector, ismatrix = isvector or function() return false end, ismatrix or function() return false end

-- A map starts: nothing has been written yet.
function double.newMap()
    nlengineguard, NativeLoaderRenderGuard = { SourceShadersV1 = function() end }, { MaterialWriters = setters }
    dofile(here .. "/../../companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua")
end

-- The setter as scripts have it: reported under the name that the game gives the caller's file, then carried out.
function double.setter(method, set)
    setters[method] = set
    return function(self, ...)
        local source = debug.getinfo(2, "S").source:gsub("^[@=]", "/"):gsub("\\", "/")
        NativeLoaderRenderGuard.MaterialWritten(self, method, source:match(".*/(lua/.*)$") or source:match("[^/]*$"), ...)
        return set(self, ...)
    end
end

double.newMap()
return double
