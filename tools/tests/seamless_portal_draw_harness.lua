-- Runs the Seamless Portals entity's shipped client file (arg[1], seamless_portal/cl_init.lua) under LuaJIT with
-- the engine instrumented, and draws portals in every branch of ENT:Draw / ENT:DrawStenciled: no ENT:GetRenderMesh,
-- no DrawModel (the path that crashes queued rendering at studiorender.dll+0x6603b), and the frame drawn as its
-- mesh with the portal's material, under the portal's transform scaled by its size, as GetRenderMesh's matrix did.
-- arg[2], the shared file (seamless_portal/sh_init.lua) that cl_init.lua includes first in the game, is loaded
-- before it: the side-count limits live there (review finding 5).
local function fail(text) io.stderr:write('FAIL: '..text..'\n') os.exit(1) end
local function check(ok,text) if not ok then fail(text) end end
local function near(a,b) return math.abs(a-b)<1e-6 end

local V={} V.__index=V
function Vector(x,y,z) return setmetatable({x or 0,y or 0,z or 0},V) end
function V:Mul(o) for i=1,3 do self[i]=self[i]*(type(o)=='number' and o or o[i]) end return self end
function V:Dot(o) return self[1]*o[1]+self[2]*o[2]+self[3]*o[3] end
function V.__eq(a,b) return a[1]==b[1] and a[2]==b[2] and a[3]==b[3] end
function V.__add(a,b) return Vector(a[1]+b[1],a[2]+b[2],a[3]+b[3]) end
function V.__sub(a,b) return Vector(a[1]-b[1],a[2]-b[2],a[3]-b[3]) end
function V.__mul(a,s) return Vector(a[1]*s,a[2]*s,a[3]*s) end
function V.__div(a,s) return Vector(a[1]/s,a[2]/s,a[3]/s) end
-- Source's AngleVectors.
local A={} A.__index=A
function Angle(p,y,r) return setmetatable({math.rad(p),math.rad(y),math.rad(r)},A) end
local function turned(a) return math.sin(a[1]),math.cos(a[1]),math.sin(a[2]),math.cos(a[2]),math.sin(a[3]),math.cos(a[3]) end
function A:Forward() local sp,cp,sy,cy=turned(self) return Vector(cp*cy,cp*sy,-sp) end
function A:Right() local sp,cp,sy,cy,sr,cr=turned(self) return Vector(-sr*sp*cy+cr*sy,-sr*sp*sy-cr*cy,-sr*cp) end
function A:Up() local sp,cp,sy,cy,sr,cr=turned(self) return Vector(cr*sp*cy+sr*sy,cr*sp*sy-sr*cy,cr*cp) end
local state={material=nil,cull=0,matrix=nil,stencil=false,draws={},textures=0,quads={},views=0,target=nil}
local drawMat
function Material(name)
 local m={name=name} if name=='models/dav0r/hoverball' then drawMat=m end
 function m:SetFloat(key,value) self[key]=value end m.SetTexture=m.SetFloat
 return m
end
color_white={255,255,255,255}
function CreateClientConVar() return {GetFloat=function() return 250 end} end
function include() end
function ScrW() return 1920 end
function ScrH() return 1080 end
function GetRenderTarget(name) return {name=name} end
function IsValid(v) return v~=nil and v~=false end
game={SinglePlayer=function() return false end}
hook={Add=function() end,Remove=function() end}
timer={Simple=function() end}
table.RemoveByValue=function() end
halo={rendered=nil,RenderedEntity=function() return halo.rendered end}
local M={} M.__index=M
-- A portal's world transform; SetScale keeps rotation and position (GMod's VMatrix:SetScale).
local function worldMatrix(entity) return setmetatable({entity=entity,scale={1,1,1}},M) end
function M:SetScale(v) self.scale={v[1],v[2],v[3]} end
function Matrix() return setmetatable({scale={1,1,1}},M) end
cam={PushModelMatrix=function(m) check(state.matrix==nil,'model matrices are not nested') state.matrix=m end,
 PopModelMatrix=function() check(state.matrix~=nil,'pop without push') state.matrix=nil end}
render={SetMaterial=function(m) state.material=m end,CullMode=function(c) state.cull=c end,ClearStencil=function() end,
 SetStencilWriteMask=function() end,SetStencilTestMask=function() end,SetStencilReferenceValue=function() end,
 SetStencilFailOperation=function() end,SetStencilZFailOperation=function() end,SetStencilPassOperation=function() end,
 SetStencilCompareFunction=function() end,SetStencilEnable=function(e) state.stencil=e end,
 DrawTextureToScreenRect=function() state.textures=state.textures+1 end,
 GetRenderTarget=function() return state.target end,
 GetViewSetup=function() state.views=state.views+1 return state.view end,
 DrawQuad=function(a,b,c,d,colour)
  state.quads[#state.quads+1]={a,b,c,d,colour=colour,material=state.material,stencil=state.stencil,matrix=state.matrix}
 end}
STENCIL_KEEP,STENCIL_REPLACE,STENCIL_ALWAYS,STENCIL_EQUAL=1,3,8,3
local Msh={} Msh.__index=Msh
function Mesh() return setmetatable({},Msh) end
function Msh:BuildFromTriangles(t) self.triangles=#t/3 end
function Msh:Draw()
 check(state.matrix~=nil,'the portal mesh is drawn under the portal model matrix')
 state.draws[#state.draws+1]={material=state.material,cull=state.cull,entity=state.matrix.entity,
  scale={state.matrix.scale[1],state.matrix.scale[2],state.matrix.scale[3]},stencil=state.stencil}
end
SeamlessPortals={Portals={},Rendering=false,claimed={}}
SeamlessPortals.IsRemixPortalClaimed=function(p) return SeamlessPortals.claimed[p]==true end
ENT={}
file={Exists=function() return false end}
if arg[2] then assert(loadfile(arg[2]))() end
assert(loadfile(arg[1]))()
check(ENT.GetRenderMesh==nil,'the portal must not define ENT:GetRenderMesh (DrawModel would draw it through studiorender)')
check(type(SeamlessPortals.GetRenderMesh)=='function','the mesh builder stays (SeamlessPortals.GetRenderMesh)')

local function portal(size,exit,backface)
 local p={size=size,sides=4,exit=exit,noBackface=backface or false}
 function p:GetSize() return Vector(self.size[1],self.size[2],self.size[3]) end
 function p:GetSidesInternal() return self.sides end
 function p:GetDisableBackface() return self.noBackface end
 function p:GetExitPortal() return self.exit end
 function p:GetWorldTransformMatrix() return worldMatrix(self) end
 function p:DrawModel() fail('DrawModel must not draw a portal (GetRenderMesh + DrawModel crashes queued rendering)') end
 return setmetatable(p,{__index=ENT})
end
local function draw(p) state.draws={} state.textures=0 state.quads={} state.material=nil p:Draw(0) return state.draws end
local r2=math.sqrt(2)
local function scaled(d,size,z) return near(d.scale[1],size[1]*r2) and near(d.scale[2],size[2]*r2) and near(d.scale[3],z) end

-- An unlinked portal: the frame (backface), then the flat face, both with the portal's material.
local alone=portal({50,40,8})
local d=draw(alone)
check(#d==2,'an unlinked portal draws its frame and its flat face: '..#d)
check(d[1].material==drawMat and d[1].cull==0 and d[1].entity==alone and scaled(d[1],alone.size,8),'the frame: the whole mesh, scaled by the portal size, portal material, normal culling')
check(d[2].material==drawMat and d[2].cull==1 and scaled(d[2],alone.size,0),'the flat face: flattened, reversed culling, the same material')
check(state.cull==0,'culling is put back')

-- A linked portal outside a portal view: the frame, then the stencilled inside and the view texture.
local exit=portal({50,50,8})
local linked=portal({50,50,8},exit)
d=draw(linked)
check(#d==2 and d[1].cull==0 and not d[1].stencil and scaled(d[1],linked.size,8),'a linked portal draws its frame first')
check(d[2].stencil and d[2].cull==1 and d[2].material==drawMat and scaled(d[2],linked.size,8),'then its inside into the stencil')
check(state.textures==1 and not state.stencil,'then the other side through the stencil, which is switched off after')
-- Inside a portal view the linked portal draws as the unlinked one.
SeamlessPortals.Rendering=true
d=draw(linked)
check(#d==2 and d[2].cull==1 and scaled(d[2],linked.size,0) and state.textures==0,'inside a portal view: frame and flat face')
SeamlessPortals.Rendering=false

-- No backface: no frame; the stencilled inside still draws with the portal's material.
local bare=portal({30,30,4},exit,true)
d=draw(bare)
check(#d==1 and d[1].stencil and d[1].material==drawMat,'a portal without backface draws only its inside')

-- A portal the Remix runtime renders, and a halo pass, draw nothing.
SeamlessPortals.claimed[linked]=true
check(#draw(linked)==0,'a portal claimed by the Remix runtime draws nothing')
SeamlessPortals.claimed[linked]=nil
halo.rendered=linked
check(#draw(linked)==0,'a halo pass draws nothing')
halo.rendered=nil

-- While Source draws the map, the renderer takes the first draw in screen coordinates for the HUD and finishes the scene
-- there. So the picture is then a quad of the 3D view, on exactly the pixels of the rectangle.
check(#state.quads==0 and state.views==0,'none of that with RTX')
NativeLoaderRasterActive=true
-- Source's projection (MatrixBuildPerspectiveX: the field of view is the horizontal one) and Direct3D 9's viewport, in
-- which pixel 0 lies at 0, not at 0.5.
local function pixel(view,at)
 local way=at-view.origin
 local depth,half=way:Dot(view.angles:Forward()),math.tan(math.rad(view.fov)/2)
 check(depth>view.znear and depth<view.zfar,'between the near and the far plane')
 return (way:Dot(view.angles:Right())/(depth*half)+1)/2*view.width,(1-way:Dot(view.angles:Up())*view.aspect/(depth*half))/2*view.height
end
for _,view in ipairs({
 {origin=Vector(1200.5,-3400.25,88),angles=Angle(12,-137,0),fov=90.18,aspect=2560/1440,width=2560,height=1440,znear=3,zfar=28377.92},
 {origin=Vector(-9000,12000,-4000),angles=Angle(-71,33,18),fov=40,aspect=4/3,width=1280,height=960,znear=7,zfar=28377.92},
}) do
 state.view=view
 d=draw(linked)
 check(#d==2 and d[1].cull==0 and d[2].stencil and scaled(d[2],linked.size,8),'the frame and the stencil as ever')
 check(state.textures==0 and #state.quads==1,'one quad instead of the rectangle')
 local q=state.quads[1]
 check(q.stencil and not state.stencil and q.matrix==nil,'through the stencil, in the world, not in the portal\'s own space')
 -- The material of render.DrawTextureToScreenRect: its shader takes the view's matrices and tests and writes no depth.
 check(q.material.name=='pp/motionblur' and q.material['$basetexture']==SeamlessPortals.GetPortalRT() and q.material['$alpha']==1 and q.colour==color_white,
  'the same picture, the same material')
 local w,h=view.width,view.height
 for i,corner in ipairs({{-.5,-.5},{w-.5,-.5},{w-.5,h-.5},{-.5,h-.5}}) do
  local x,y=pixel(view,q[i])
  check(math.abs(x-corner[1])<1e-4 and math.abs(y-corner[2])<1e-4,('corner %d lies at %.5f %.5f, not at %.1f %.1f'):format(i,x,y,corner[1],corner[2]))
 end
end
-- Into another target (the add-on composes its picture in one; the game draws reflections into others) it is the rectangle.
state.target={name='another target'} state.view=nil
draw(linked)
check(state.textures==1 and #state.quads==0,'a render target gets the rectangle')
state.target=nil NativeLoaderRasterActive=false
draw(linked)
check(state.textures==1 and #state.quads==0,'and so does the screen with RTX again')

-- The mesh: one per number of sides, kept.
check(SeamlessPortals.GetRenderMesh(4)==SeamlessPortals.GetRenderMesh(4),'the mesh of a side count is built once')
check(SeamlessPortals.GetRenderMesh(6).triangles==18,'six sides: a cap triangle and two wall triangles each')
print('PASS: portals draw their mesh directly')
