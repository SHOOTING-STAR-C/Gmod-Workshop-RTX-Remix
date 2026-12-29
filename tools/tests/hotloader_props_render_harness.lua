-- Runs the Model Hotloader's actual props/render.lua (arg[1]) with the engine instrumented:
-- builds a static prop through the real preparation hooks, draws it, and checks that no
-- entity draws it through GetRenderMesh/DrawModel (the queued-rendering crash), the model
-- matrix, the colour materials and that released meshes outlive the frames that may draw them.
local function fail(text) io.stderr:write('FAIL: '..text..'\n') os.exit(1) end
local function check(ok,text) if not ok then fail(text) end end
local function near(a,b) return math.abs(a-b)<1e-4 end

-- Vectors, angles and matrices with Source's conventions.
local V={} V.__index=V
function Vector(x,y,z) return setmetatable({x=x or 0,y=y or 0,z=z or 0},V) end
function V.__add(a,b) return Vector(a.x+b.x,a.y+b.y,a.z+b.z) end
function V.__sub(a,b) return Vector(a.x-b.x,a.y-b.y,a.z-b.z) end
function V.__mul(a,b) if type(a)=='number' then a,b=b,a end return Vector(a.x*b,a.y*b,a.z*b) end
function V.__unm(a) return Vector(-a.x,-a.y,-a.z) end
function V:Dot(b) return self.x*b.x+self.y*b.y+self.z*b.z end
function V:DistToSqr(b) local d=self-b return d:Dot(d) end
local A={} A.__index=A
function Angle(p,y,r) return setmetatable({p=p or 0,y=y or 0,r=r or 0},A) end
local function trig(a) local rad=math.pi/180 return math.sin(a.p*rad),math.cos(a.p*rad),math.sin(a.y*rad),math.cos(a.y*rad),math.sin(a.r*rad),math.cos(a.r*rad) end
function A:Forward() local sp,cp,sy,cy=trig(self) return Vector(cp*cy,cp*sy,-sp) end
function A:Right() local sp,cp,sy,cy,sr,cr=trig(self) return Vector(-sr*sp*cy+cr*sy,-sr*sp*sy-cr*cy,-sr*cp) end
function A:Up() local sp,cp,sy,cy,sr,cr=trig(self) return Vector(cr*sp*cy+sr*sy,cr*sp*sy-sr*cy,cr*cp) end
angle_zero=Angle(0,0,0) vector_origin=Vector(0,0,0)
function LocalToWorld(lp,_,pos,ang) return pos+ang:Forward()*lp.x-ang:Right()*lp.y+ang:Up()*lp.z,ang end
function WorldToLocal(wp,_,pos,ang) local d=wp-pos return Vector(d:Dot(ang:Forward()),-d:Dot(ang:Right()),d:Dot(ang:Up())),angle_zero end
local M={} M.__index=M
function Matrix(rows) check(type(rows)=='table' and #rows==4,'the model matrix is built from its four rows') return setmetatable({rows=rows},M) end
function M:apply(v) local r=self.rows return Vector(r[1][1]*v.x+r[1][2]*v.y+r[1][3]*v.z+r[1][4],r[2][1]*v.x+r[2][2]*v.y+r[2][3]*v.z+r[2][4],r[3][1]*v.x+r[3][2]*v.y+r[3][3]*v.z+r[3][4]) end
local C={} C.__index=C
function Color(r,g,b,a) return setmetatable({r=r,g=g,b=b,a=a or 255},C) end
color_white=Color(255,255,255,255)

-- The engine and GMod libraries the file uses.
local FRAME,NOW=1,0
function FrameNumber() return FRAME end
function SysTime() return NOW end
function RealTime() return NOW end
function IsValid(v) return v~=nil and v~=false and (type(v)~='table' or not v.removed) end
function istable(v) return type(v)=='table' end
function isnumber(v) return type(v)=='number' end
function EyeAngles() return Angle(0,0,0) end
math.Clamp=function(v,lo,hi) return math.min(math.max(v,lo),hi) end
function Lerp(t,a,b) return a+(b-a)*t end
local bitlib=require('bit') bit={bor=bitlib.bor,band=bitlib.band,bnot=bitlib.bnot}
local hooks={}
hook={Add=function(event,name,fn) hooks[event]=hooks[event] or {} hooks[event][name]=fn end,Run=function() end,
 Remove=function(event,name) if hooks[event] then hooks[event][name]=nil end end}
local function run(event,...) for _,fn in pairs(hooks[event] or {}) do fn(...) end end
cvars={AddChangeCallback=function() end}
concommand={Add=function() end}
net={Receive=function() end}
util={JSONToTable=function() return nil end}
CreateClientConVar=function() return {GetBool=function() return true end} end
ents={CreateClientside=function() fail('a static prop piece must not be an entity (GetRenderMesh + DrawModel crashes queued rendering)') end}
scripted_ents={Register=function() fail('no proxy entity class may be registered') end}
local Mat={} Mat.__index=Mat
local created={}
-- The game's textures. One made of a picture file has nothing to come back from: when the game makes every material again,
-- it deletes the textures that nobody holds just then, and no material does. From then on the name gives the missing
-- texture, for which GetTexture answers nothing. Any other texture is read again from its own file.
local pictures,loads={},0 -- by name: what Lua has of a picture (its material, its texture); and how often one was asked for by its file
function Mat:GetTexture(key)
 local name=self.params[key] or key=='$basetexture' and 'texture/'..self.name or nil
 if not name or self.missing and self.missing[key] then return end
 local texture={GetName=function() return name end,IsError=function() return false end}
 if pictures[name] then pictures[name][texture]=true end
 return texture
end
function Mat:SetVector(k,v) self.params[k]=v end
function Mat:SetFloat(k,v) self.params[k]=v end
function Mat:SetInt(k,v) self.params[k]=v end
function Mat:GetInt(k) return self.params[k] end
function Mat:Recompute() self.recomputed=(self.recomputed or 0)+1 end
function Material(path)
 local m=setmetatable({name=path,params={}},Mat)
 if path:find('%.png$') then local name='texture/'..path loads=loads+1 pictures[name]=pictures[name] or setmetatable({},{__mode='k'}) pictures[name][m]=true end
 return m
end
function CreateMaterial(name,shader,params)
 check(shader=='VertexLitGeneric','prop materials stay VertexLitGeneric')
 if created[name] then return created[name] end
 local first={['$flags']=params['$translucent']==1 and 2097152 or 0} for k,v in pairs(params) do first[k]=v end
 created[name]=setmetatable({name=name,first=first},Mat) created[name]:reload() return created[name]
end
-- The game makes a material again from what it was created with: what Lua has set since is gone.
function Mat:reload()
 self.params={} for k,v in pairs(self.first) do self.params[k]=v end
 self.missing={} for _,key in ipairs({'$basetexture','$bumpmap'}) do local name=self.first[key] self.missing[key]=name and name:find('%.png$') and not pictures[name] or nil end
end
local function reloadMaterials()
 collectgarbage() collectgarbage()
 for name,holders in pairs(pictures) do if not next(holders) then pictures[name]=nil end end
 for _,m in pairs(created) do m:reload() end
end
local meshes,draws,destroyed={}, {}, 0
local fixed=true -- RTX Remix's fixed shaders draw: a mesh gets no tangents from a material then
local Msh={} Msh.__index=Msh
function Mesh(mat) local m=setmetatable({material=mat,tangents=not fixed and mat.params['$bumpmap']~=nil},Msh) meshes[#meshes+1]=m return m end
function Msh:BuildFromTriangles(vertices) if self.refused then error('no room') end self.count=#vertices self.vertices={unpack(vertices,1,math.min(#vertices,3))} end
local state={matrix=nil,material=nil,modulation={.25,.5,.75},blend=.6,pushes=0}
function Msh:Draw()
 check(not self.destroyed,'a destroyed mesh was drawn')
 check(state.matrix~=nil,'a piece is drawn under the prop model matrix')
 check(state.modulation[1]==1 and state.modulation[2]==1 and state.modulation[3]==1 and state.blend==1,'the caller modulation does not tint the meshes twice')
 draws[#draws+1]={mesh=self,material=state.material,matrix=state.matrix}
end
function Msh:Destroy() check(not self.destroyed,'a mesh was destroyed twice') self.destroyed=true destroyed=destroyed+1 end
cam={PushModelMatrix=function(m) check(state.matrix==nil,'model matrices are not nested') state.matrix=m state.pushes=state.pushes+1 end,
 PopModelMatrix=function() check(state.matrix~=nil,'pop without push') state.matrix=nil end}
render={SetMaterial=function(m) state.material=m end,SuppressEngineLighting=function() end,SetModelLighting=function() end,
 ComputeLighting=function() return Vector(.5,.5,.5) end,RenderFlashlights=function(fn) state.flashlight=true fn() state.flashlight=false end,
 GetColorModulation=function() return unpack(state.modulation) end,SetColorModulation=function(r,g,b) state.modulation={r,g,b} end,
 GetBlend=function() return state.blend end,SetBlend=function(b) state.blend=b end}
local Ent={} Ent.__index=Ent
function Ent:DrawModel() fail('DrawModel must not draw a static prop') end

-- The prop: three materials (opaque, blended, a masked one that is fully cut out), one part each.
local ID=string.rep('a',64)
local info={name='Fixture',format='pmx',mins={-10,-10,0},maxs={10,10,20},render_origin={1,2,3},
 materials={{base_texture='',color={1,.5,.25,1},alpha_mode='opaque'},{base_texture='',color={1,1,1,.5},alpha_mode='blend'},
  {base_texture='',color={1,1,1,.1},alpha_mode='mask',alpha_cutoff=.5}},
 parts={{count=6,material=0},{count=3,material=1},{count=3,material=2}}}
local waiting={} timer={Simple=function(_,fn) waiting[#waiting+1]=fn end}
local RELIEF=string.rep('b',64)
local batches,cost=0,0 -- how many, and the seconds each takes
local native={PropHas=function(id) return id==ID or id==RELIEF end,PropCollisionBlob=function() return nil end,
 PropReadMeshBatch=function(_,part,offset,count) batches=batches+1 NOW=NOW+cost local batch={} for i=1,count do batch[i]={pos=Vector(offset+i,part,0)} end return batch end,
 PropRelease=function() end}
local P={native=native,MinScale=.01,MaxScale=100,Info={}}
function P.ValidID(id) return type(id)=='string' and #id==64 end
function P.Vector(v) return Vector(v[1],v[2],v[3]) end
-- A second prop: a normal map (two pieces, one see-through), a gloss without one, a surface that is nothing but holes, and
-- pieces of other models drawn with those models' materials, one with a normal map and one without.
local other={['models/steel']='models/steel_normal',['models/plain']=false}
local relief={name='Relief',format='glb',mins={-1,-1,-1},maxs={1,1,1},separated_from={kind='model'},materials={
  {base_texture='c1',normal_texture='n1',color={1,1,1,1},alpha_mode='opaque'},{base_texture='',normal_texture='n1',color={1,1,1,.5},alpha_mode='blend'},
  {base_texture='',color={1,1,1,1},alpha_mode='opaque',pbr={roughness=.2,metallic=1}},{base_texture='',normal_texture='n1',color={1,1,1,.1},alpha_mode='mask',alpha_cutoff=.5},
  {base_texture='',color={1,1,1,1},alpha_mode='opaque',source_material='models/steel'},{base_texture='',color={1,1,1,1},alpha_mode='opaque',source_material='models/plain'}},
 parts={{count=1500,material=0},{count=600,material=1},{count=3,material=2},{count=3,material=3},{count=3,material=4},{count=3,material=5}}}
local plainMaterial=Material
function Material(path) local m=plainMaterial(path) if other[path] then m.params['$bumpmap']=other[path] end function m:IsError() return false end return m end
function P.Load(id,cb) cb(id==RELIEF and relief or info) end
function P.Forget(id) P.Info[id]=nil end
mmdhl={props=P,L=function(k) return k end}

assert(loadfile(arg[1]))()
check(P.RetireFrames and P.RetireFrames>=2,'released meshes wait for queued frames')

-- Build through the real preparation hooks (AcquireRender of a fresh id starts it).
local entry=P.AcquireRender(ID)
for _=1,20 do run('Think') if entry.state=='ready' then break end end
check(entry.state=='ready','the prop prepares through its Think hooks: '..tostring(entry.state)..' '..tostring(entry.error))
check(#entry.pieces==3 and #entry.opaque==2 and #entry.blended==1,'three pieces, two opaque and one blended')
for _,piece in ipairs(entry.pieces) do check(piece.entity==nil,'no piece holds an entity') check(piece.mesh~=nil,'each piece keeps its mesh') end

-- Opaque pass: one push, every visible opaque piece with its own material, under the right matrix.
local pos,ang,scale=Vector(100,-50,25),Angle(10,90,5),2
check(P.DrawAsset(ID,pos,ang,false,nil,scale,false),'a ready prop draws')
check(#draws==1,'the fully cut-out masked piece is skipped; the opaque piece is drawn: '..#draws)
check(draws[1].material==entry.materials[1],'the plain material for a white prop')
check(state.modulation[1]==.25 and state.modulation[2]==.5 and state.modulation[3]==.75 and state.blend==.6,'the caller modulation is restored')
local m=draws[1].matrix
local origin=LocalToWorld(Vector(1,2,3)*scale,angle_zero,pos,ang)
for _,v in ipairs({Vector(0,0,0),Vector(1,0,0),Vector(0,1,0),Vector(0,0,1),Vector(3,-4,5)}) do
 local want=origin+ang:Forward()*(v.x*scale)-ang:Right()*(v.y*scale)+ang:Up()*(v.z*scale)
 local got=m:apply(v)
 check(near(got.x,want.x) and near(got.y,want.y) and near(got.z,want.z),'model matrix places a vertex as the proxy entity did')
end

-- Lighting and flashlights: with lighting the pieces are drawn twice (colour, flashlight pass).
draws={}
check(P.DrawAsset(ID,pos,ang,true,nil,1,{}),'translucent pass draws')
check(#draws==2 and draws[1].material==entry.materials[2],'the blended piece in the colour pass and again in the flashlight pass')

-- A colour: its own translucent material, made once and reused.
draws={}
local ghost=Color(160,220,255,150)
P.DrawAsset(ID,pos,ang,false,ghost,1,false)
local tinted=draws[1].material
check(tinted~=entry.materials[1],'a coloured prop draws with a material of its colour')
check(bitlib.band(tinted.params['$flags'],2097152)~=0 and near(tinted.params['$alpha'],150/255),'alpha below one makes the colour material translucent')
local c2=tinted.params['$color2']
check(type(c2)=='table' and near(c2.x,160/255) and near(c2.y,.5*220/255) and near(c2.z,.25*255/255),'$color2 is the base colour times the prop colour')
draws={}
P.DrawAsset(ID,pos,ang,false,ghost,1,false)
check(draws[1].material==tinted,'the same colour reuses its material')
-- Nine colours: the least recently used of eight takes the ninth.
for i=1,9 do FRAME=FRAME+1 draws={} P.DrawAsset(ID,pos,ang,false,Color(i,i,i,255),1,false) end
check(#entry.tints==P.MaxTints,'at most eight colours per prop: '..#entry.tints)
local reused=draws[1].material
check(near(reused.params['$color2'].x,9/255) and bitlib.band(reused.params['$flags'],2097152)==0,'a reused colour material takes the new colour and opacity')

-- Release: meshes outlive the frames a queued renderer may still draw.
local before=destroyed
P.DestroyRender(ID)
check(destroyed==before,'a released mesh is not destroyed at once')
for _=1,P.RetireFrames-1 do FRAME=FRAME+1 run('Think') end
check(destroyed==before,'released meshes wait '..P.RetireFrames..' frames')
FRAME=FRAME+1 run('Think')
check(destroyed==before+3,'then all three are destroyed: '..(destroyed-before))
check(P.DrawAsset(ID,pos,ang,false,nil,1,false)==false,'a released prop no longer draws')

-- A frame counter that goes back (a new map) still releases a retired mesh.
entry=P.AcquireRender(ID)
for _=1,20 do run('Think') if entry.state=='ready' then break end end
P.DestroyRender(ID)
FRAME=1 run('Think')
check(destroyed==before+6,'meshes retired before a frame counter reset are destroyed')
print('PASS: static props draw their meshes directly')

-- The RTX package's live switch. The game makes every material again; the prop stays in view meanwhile.
local function nextFrame() FRAME=FRAME+1 local read=batches run('Think') return batches-read end
local function change(source)
 if source then run('NativeLoaderRendererChanged',false) else NativeLoaderDX9Active=false end
 fixed=not source reloadMaterials()
 if source then NativeLoaderDX9Active=true end
 local before=hooks.Think['MMDHL.PropRelief'] run('NativeLoaderShaderChanged',source) if not source then run('NativeLoaderRendererChanged',true) end
 check(hooks.Think['MMDHL.PropRelief']==before,'a Think hook was added while the game went through them')
 local list=waiting waiting={} for _,fn in ipairs(list) do fn() end
end
local function shown()
 draws={} P.DrawAsset(RELIEF,pos,ang,false,nil,1,false) P.DrawAsset(RELIEF,pos,ang,true,nil,1,false)
 local list={} for _,d in ipairs(draws) do for i,piece in ipairs(entry.pieces) do if piece.mesh==d.mesh then list[i]=d.mesh end end end
 check(#draws==5,'a piece is missing from the picture: '..#draws) return list
end
local function working() return hooks.Think['MMDHL.PropRelief']~=nil end
entry=P.AcquireRender(RELIEF)
for _=1,20 do run('Think') if entry.state=='ready' then break end end
check(entry.state=='ready' and #entry.pieces==6,'the second prop prepares: '..tostring(entry.error))
local rtx=shown() for i,m in pairs(rtx) do check(not m.tangents and entry.pieces[i].tangents==nil,'a mesh made for RTX has tangents') end
local function keepsRTX(why) local now=shown() for i,m in pairs(rtx) do check(now[i]==m and not m.destroyed,why..' ('..i..')') end end
-- Nine colours: the first slot has another one now than the material was made with.
for i=1,9 do FRAME=FRAME+1 P.DrawAsset(RELIEF,pos,ang,false,Color(i*20,10,10,i==9 and 128 or 255),1,false) end
local function colours()
 for _,slot in ipairs(entry.tints) do for i,mat in pairs(slot.materials) do
  local color=mat.params['$color2']
  check(type(color)=='table' and near(color.x,slot.color.r/255) and near(mat.params['$alpha'],slot.color.a/255),'a colour is the first one again')
  check((bitlib.band(mat.params['$flags'],2097152)~=0)==(slot.color.a<255),'a colour lost its opacity')
 end end
end
check(near(entry.tints[1].color.r,180) and entry.tints[1].color.a==128 and not working(),'the first slot took the ninth colour') colours()
-- Every picture a material was made with, for the prop as it is and in each colour. Lua has collected its garbage by the first change.
local function pictured(why)
 local named=0
 for name,m in pairs(created) do for _,key in ipairs({'$basetexture','$bumpmap'}) do if m.first[key] then named=named+1 check(m:GetTexture(key),why..', '..name..' has the missing texture for '..key) end end end
 check(named>20 and loads==2,why..', '..named..' textures of materials, pictures asked for '..loads..' times')
end
pictured('under RTX')
cost=.0011 -- a batch is half of what a frame has for this
local made=#meshes
for visit=1,2 do
 change(true) colours() pictured('in Source') keepsRTX('the prop waits for its new meshes')
 local frames=0 while working() do frames=frames+1 check(nextFrame()<=2,'more than two milliseconds in a frame') shown() check(frames<20,'no end of it') end
 check(frames>=3 and #meshes==made+3,'meshes made for a visit: '..#meshes-made..' in '..frames..' frames') made=#meshes
 local source=shown()
 for i,m in pairs(source) do local wanted=i==1 or i==2 or i==5 check((m~=rtx[i])==wanted and m.tangents==wanted and not rtx[i].destroyed,'piece '..i..' has the wrong mesh in Source') end
 check(source[1].count==1500 and source[2].count==600 and source[5].count==3 and source[1].vertices[1].pos.x==1 and source[1].vertices[3].pos.x==3 and source[2].vertices[1].pos.y==1,'a new mesh holds other vertices')
 local lost,read=destroyed,batches
 change(false) colours() pictured('back under RTX') keepsRTX('RTX draws another mesh than before')
 for _=1,P.RetireFrames+1 do nextFrame() end
 check(destroyed==lost+3 and batches==read and #meshes==made and not working(),'what Source drew stays, or RTX makes meshes')
 keepsRTX('RTX lost a mesh')
end
-- Taken back while the game stands still for it, a change makes every material twice, and nobody is told of other shaders.
run('NativeLoaderRendererChanged',false) reloadMaterials() reloadMaterials() run('NativeLoaderRendererChanged',true)
colours() pictured('after a change taken back at once') keepsRTX('a change taken back at once') check(not working() and #meshes==made)
-- Back before the meshes are made, and a mesh the game refuses: the prop keeps what it has.
change(true) nextFrame() check(working(),'done too early') change(false) check(not working() or nextFrame()==0,'RTX goes on making meshes for Source') keepsRTX('a visit cut short')
local build=Msh.BuildFromTriangles Msh.BuildFromTriangles=function() error('no room') end local lost=destroyed made=#meshes
change(true) while working() do nextFrame() end Msh.BuildFromTriangles=build
check(destroyed==lost+3 and #meshes==made+3,'a refused mesh stays') keepsRTX('a refused mesh is drawn')
change(false)
-- The natives answer nil for geometry they no longer have.
local read=native.PropReadMeshBatch native.PropReadMeshBatch=function() return nil,'Prop is still loading' end made=#meshes
change(true) nextFrame() nextFrame() native.PropReadMeshBatch=read
check(not working() and #meshes==made,'asks again and again for geometry that is gone') keepsRTX('geometry that is gone')
change(false)
-- Let go in the middle of it: nothing is left behind.
change(true) nextFrame() check(working(),'done too early') P.DestroyRender(RELIEF)
for _=1,P.RetireFrames+3 do nextFrame() end
check(not working(),'work goes on for a prop that is gone') for _,m in ipairs(meshes) do check(m.destroyed,'a mesh is left of a prop that is gone') end
-- The game keeps the materials of a prop that is gone, and makes them again as well: they have their pictures when it is back.
change(false) change(true) entry=nil
-- Loaded while Source draws it has them at once, on a later visit as well. RTX draws it as it is.
entry=P.AcquireRender(RELIEF) made=#meshes
for _=1,60 do nextFrame() if entry.state=='ready' then break end end
pictured('gone during a change and loaded again')
rtx=shown() check(rtx[1].tangents and rtx[2].tangents and entry.pieces[1].tangents==true,'a prop loaded in Source has no tangents')
change(false) check(not working()) keepsRTX('a prop loaded in Source')
change(true) while working() do nextFrame() end keepsRTX('a prop loaded in Source is made again') check(#meshes==made+6)
NativeLoaderDX9Active=nil
print('PASS: static props keep their colours and normal maps through a change of renderer')
