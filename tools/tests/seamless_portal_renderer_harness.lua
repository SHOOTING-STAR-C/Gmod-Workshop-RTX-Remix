-- A change of renderer with linked Seamless Portals on the map (test_render_mesh_entities.py runs this): the add-on's four
-- client files, turned into plain Lua, run together under LuaJIT, a frame at a time, against a small engine and a Remix API
-- that writes down what is asked of it. See the adjacent .md.
-- Usage: luajit <this> <sh_init.lua> <cl_init.lua> <cl_remix_portals.lua> <cl_render_core.lua>
local function fail(text) io.stderr:write('FAIL: ' .. text .. '\n') os.exit(1) end
local function check(ok, text) if not ok then fail(text) end end
local function equal(a, b, text) if a ~= b then fail(text .. ': expected ' .. tostring(b) .. ', got ' .. tostring(a)) end end

---------------------------------------------------------------------------------------------------- the engine
local V = {}
V.__index = function(v, k)
	if k == 'x' then return rawget(v, 1) elseif k == 'y' then return rawget(v, 2) elseif k == 'z' then return rawget(v, 3) end
	return V[k]
end
function Vector(x, y, z) if type(x) == 'table' then x, y, z = x[1], x[2], x[3] end return setmetatable({ x or 0, y or 0, z or 0 }, V) end
V.__add = function(a, b) return Vector(a[1] + b[1], a[2] + b[2], a[3] + b[3]) end
V.__sub = function(a, b) return Vector(a[1] - b[1], a[2] - b[2], a[3] - b[3]) end
V.__mul = function(a, b)
	if type(b) == 'number' then return Vector(a[1] * b, a[2] * b, a[3] * b) end
	return Vector(a[1] * b[1], a[2] * b[2], a[3] * b[3])
end
V.__div = function(a, b) return a * (1 / b) end
function V:Set(o) self[1], self[2], self[3] = o[1], o[2], o[3] end
function V:Add(o) self:Set(self + o) end
function V:Sub(o) self:Set(self - o) end
function V:Mul(o) self:Set(self * o) end
function V:Div(o) self:Set(self / o) end
function V:Dot(o) return self[1] * o[1] + self[2] * o[2] + self[3] * o[3] end
function V:LengthSqr() return self:Dot(self) end
function V:DistToSqr(o) return (self - o):LengthSqr() end
local A = {}
A.__index = A
function Angle(p, y, r) return setmetatable({ p or 0, y or 0, r or 0 }, A) end
function A:Set(o) self[1], self[2], self[3] = o[1], o[2], o[3] end
function A:Forward() return Vector(1, 0, 0) end
function A:Right() return Vector(0, -1, 0) end
function A:Up() return Vector(0, 0, 1) end

CLIENT, SERVER = true, false
NativeLoaderRTXStart = function() return true end
local frame, noop = 100, function() end
function FrameNumber() return frame end
function IsValid(v) return v ~= nil and v ~= false and v.removed == nil end
include, AddCSLuaFile = noop, noop
file = { Exists = function() return false end }
game = { SinglePlayer = function() return false end, Get3DSkyboxInfo = noop }
function math.Clamp(v, low, high) return math.max(low, math.min(high, v)) end
function ScrW() return 1920 end
function ScrH() return 1080 end
function Color() return {} end
color_white = Color()
local messages = {}
MsgN = noop
function MsgC(...) for i = 1, select('#', ...) do local part = select(i, ...) if type(part) == 'string' then messages[#messages + 1] = part end end end
local vars = { sv_skyname = 'sky', r_3dsky = '1' }
function GetConVar(name)
	return { GetString = function() return vars[name] end, GetFloat = function() return tonumber(vars[name]) or 0 end,
		GetInt = function() return tonumber(vars[name]) or 0 end, GetBool = function() return vars[name] ~= '0' end }
end
function CreateClientConVar(name, value) vars[name] = vars[name] or value return GetConVar(name) end
cvars = { AddChangeCallback = noop }
local hooks = {}
hook = { Add = function(event, id, fn) hooks[event .. '/' .. id] = fn end, Remove = noop }
timer = { Simple = function(_, fn) fn() end, Create = noop }
util = { CRC = function(text) return tostring(#text + 7) end, IsSkyboxVisibleFromPoint = function() return false end }
halo = { RenderedEntity = noop }
table.RemoveByValue = function(t, value) for i = #t, 1, -1 do if t[i] == value then table.remove(t, i) end end end
function Material(name) return { name = name, SetFloat = noop, SetTexture = noop } end
function GetRenderTarget(name) return { name = name } end
function Mesh() return { BuildFromTriangles = noop, Draw = noop } end
cam = setmetatable({}, { __index = function() return noop end })
local views, pictures, targets = 0, 0, {} -- what the add-on's own path draws: views of the other side, and pictures on the screen
render = setmetatable({
	PushRenderTarget = function(target) targets[#targets + 1] = target end,
	PopRenderTarget = function() targets[#targets] = nil end,
	GetRenderTarget = function() return targets[#targets] end,
	RenderView = function() views = views + 1 end,
	GetViewSetup = function()
		return { origin = Vector(), angles = Angle(), fov = 90, aspect = 16 / 9, width = 1920, height = 1080, znear = 7, zfar = 28377 }
	end,
	DrawQuad = function() if #targets == 0 then pictures = pictures + 1 end end,
	DrawTextureToScreenRect = function() if #targets == 0 then pictures = pictures + 1 end end,
}, { __index = function() return noop end })

local calls, slots = {}, 8 -- what Remix was asked for, and how many portal surfaces its runtime has
local function api(name, result) return function(...) calls[#calls + 1] = name return type(result) == 'function' and result(...) or result end end
local made = 0
local function number() made = made + 1 return made end
RemixMaterial = {
	GetPortalCapabilities = function() return { available = true, supportsPersistentInstances = true, maxActivePortalSurfaces = slots } end,
	CreatePortalMaterial = api('material', number), DestroyMaterial = api('no material') }
RemixMesh = { CreateMesh = api('mesh', number), DestroyMesh = api('no mesh') }
local places = {} -- instance -> x of its place
RemixInstance = {
	CreatePersistentInstance = api('instance', function(info) local id = number() places[id] = info.transform[1][4] return id end),
	UpdatePersistentInstance = api('moved', function(id, info) check(places[id], 'an update goes to a live instance') places[id] = info.transform[1][4] return true end),
	DestroyPersistentInstance = api('no instance', function(id) check(places[id], 'a live instance is taken away') places[id] = nil end) }

ENT = {}
for _, path in ipairs(arg) do assert(loadfile(path))() end
SeamlessPortals.TransformPortal = function() return Vector(), Angle() end
local scene = assert(hooks['RenderScene/seamless_portals_draw'], 'the portal views are drawn before the scene')

local count = 0
local function portal(x)
	count = count + 1
	local index, pos = count, Vector(x, 0, 0)
	local p = setmetatable({ EntIndex = function() return index end, GetPos = function() return Vector(pos) end, IsDormant = function() return false end,
		GetUp = function() return Vector(-1, 0, 0) end, GetRight = function() return Vector(0, 1, 0) end, GetForward = function() return Vector(0, 0, 1) end,
		GetSizeInternal = function() return Vector(50, 50, 8) end, GetSidesInternal = function() return 4 end, BoundingRadius = function() return 70 end,
		GetDisableBackface = function() return false end, GetExitPortal = function(self) return self.exit end,
		GetWorldTransformMatrix = function() return { SetScale = noop } end }, { __index = ENT })
	function p:Move(to) pos = Vector(to, 0, 0) end
	function p:Remove() self:OnRemove() self.removed = true table.RemoveByValue(SeamlessPortals.Portals, self) end
	p:Initialize()
	return p
end
local function link(a, b) a.exit, b.exit = b, a end
-- One picture: the views of the other sides, then every portal in the scene. Returns what was drawn and what Remix was asked.
local function picture()
	frame, views, pictures, calls = frame + 1, 0, 0, {}
	scene(Vector(), Angle(), 90)
	equal(#targets, 0, 'the render targets are put back')
	for _, p in ipairs(SeamlessPortals.Portals) do p:Draw(0) end
	return views, pictures, table.concat(calls, ', ')
end
local function claimed(p) return SeamlessPortals.IsRemixPortalClaimed(p) end
local function source(on) NativeLoaderRasterActive = on end

---------------------------------------------------------------------------------------------------- RTX, as ever
local a, b = portal(200), portal(400)
link(a, b)
local seen, shown, asked = picture()
check(claimed(a) and claimed(b), 'with RTX the pair is Remix\'s')
equal(asked, 'material, mesh, material, mesh, instance, instance', 'Remix gets the pair')
equal(seen + shown, 0, 'and the add-on draws nothing of it')
for _ = 1, 3 do
	seen, shown, asked = picture()
	check(claimed(a) and asked == '' and seen + shown == 0, 'a portal that rests asks for nothing more: ' .. asked)
end

---------------------------------------------------------------------------------------------------- Source draws the map
source(true)
for i = 1, 3 do
	seen, shown, asked = picture()
	check(not claimed(a) and not claimed(b), 'nobody claims a pair that Remix would not show')
	equal(seen, 2, 'the other sides are rendered (picture ' .. i .. ')')
	equal(shown, 2, 'and shown in both openings')
	equal(asked, '', 'Remix is left alone')
end
equal(#messages, 0, 'nothing is wrong, so nothing is said')
-- What changes meanwhile: one portal moves, another pair comes.
b:Move(450)
local c, d = portal(300), portal(500)
link(c, d)
seen, shown, asked = picture()
check(seen == 4 and shown == 4 and asked == '', 'a pair made in Source is drawn too')

---------------------------------------------------------------------------------------------------- and back
source(false)
seen, shown, asked = picture()
check(claimed(a) and claimed(b) and claimed(c) and claimed(d), 'the first picture after it claims every pair again')
equal(asked, 'moved, material, mesh, material, mesh, instance, instance', 'what moved is moved, what rested stays, the new pair is made')
equal(seen + shown, 0, 'the add-on draws nothing')
local at = {}
for _, x in pairs(places) do at[#at + 1] = x end
table.sort(at)
equal(table.concat(at, ' '), '200 300 450 500', 'each portal stands where it is')

-- A pair that is taken apart in Source, and one that is removed there, are gone at the return.
source(true)
picture()
a.exit, b.exit = nil, nil
calls = {}
c:Remove() d:Remove()
equal(table.concat(calls, ', '), 'no instance, no instance, no mesh, no material, no mesh, no material', 'a removed portal takes its things with it')
source(false)
seen, shown, asked = picture()
check(not claimed(a) and not claimed(b), 'a portal without an exit is nobody\'s')
equal(asked, 'no instance, no instance', 'and Remix forgets it')
equal(next(places), nil, 'nothing is left behind')

-- Without a runtime that can do it, the add-on draws with RTX too, and says so once.
link(a, b)
slots = 0
seen, shown = picture()
check(seen == 2 and shown == 2 and #messages > 0, 'the old way stays what it was')
print('PASS: portals change with the renderer')
