-- MIT. What a pane looks like (ADR 0550): its glass, the walls of its holes, its cracks. Client only; shape.lua has the numbers.
-- Each kind of surface is a texture of ours, 16 x 16 dark pixels whose only job is a Remix hash: the package's Remix mod
-- (rtx-remix/mods/nlglass_rtx) has the material behind it. Whoever plays without the package's files sees the game's own glass.
-- NET: units a repeat of the wire net. DROPS: units a repeat of the rain that runs down.
-- BEHIND: how far off a pane behind the eye is still drawn.
local L={NEAR=1600,BEHIND=1500,NET=4,DROPS=16,raining=false}
NLGlass.Look=L
local S=NLGlass.Shape
L.Traced=file.Exists("materials/nlglass/crack.vtf","GAME")
local function surface(name)
    return CreateMaterial("nlglass_"..name,"UnlitGeneric",{["$basetexture"]="nlglass/"..name,["$nocull"]="1"})
end
if L.Traced then
    L.Clear,L.Edge,L.Crack,L.Crush="nlglass/clear",surface("edge"),surface("crack"),surface("crush")
    L.Craze,L.Crumb,L.Pile,L.Wire=surface("craze"),surface("crumb"),surface("pile"),surface("wire")
    L.Rain=surface("rain")
    -- An ordinary soft sprite: the renderer lights what is translucent, white and not additive.
    L.Dust=CreateMaterial("nlglass_dust","UnlitGeneric",{["$basetexture"]="nlglass/dust",["$translucent"]="1",["$vertexcolor"]="1",["$vertexalpha"]="1",["$nocull"]="1"})
else
    L.Clear="models/props_combine/health_charger_glass"
    L.Crack=CreateMaterial("nlglass_frost_lit","VertexLitGeneric",{["$basetexture"]="models/debug/debugwhite",
        ["$translucent"]="1",["$alpha"]="0.65",["$color"]="[0.65 0.72 0.76]",["$nocull"]="1"})
    L.Edge,L.Crush=Material(L.Clear),L.Crack
end
-- The materials a server may name: its own choice of glass, never a file of another add-on's making.
L.Glass={["nlglass/clear"]=true,["nlglass/green"]=true,["nlglass/bronze"]=true,["nlglass/grey"]=true,["nlglass/blue"]=true,["nlglass/frost"]=true}
-- While Source draws the world (ADR 0630) the same meshes have other materials: our own pictures as the game's pictures, lit as the game's models are. A view of a
-- camera under fixed shaders, and the moment while one renderer takes over from the other, have plain glass instead: there a tag would be a dark board.
L.Raster=Material("models/props_combine/health_charger_glass")
local detailed=L.Traced and file.Exists("materials/nlglass/source/crack.vtf","GAME")
local source={}
local function lit(name,picture,more)
    local t={["$basetexture"]=picture,["$nocull"]="1",["$model"]="1"}
    for key,value in pairs(more or {}) do t[key]=value end
    return CreateMaterial("nlglass_lit_"..name,"VertexLitGeneric",t)
end
local function prepare()
    for _,kind in ipairs({"Crack","Crush","Edge","Wire","Craze","Crumb","Pile"}) do
        local name=string.lower(kind)
        source[L[kind]]=lit(name,"nlglass/source/"..name,kind~="Crumb" and {["$translucent"]="1"} or nil) -- (a die has no holes: near ones hide those behind)
    end
    source[L.Material("nlglass/frost")]=lit("frost","nlglass/source/frost",{["$translucent"]="1"})
    local tints={clear="[0.69 0.81 0.85]",green="[0.33 0.65 0.52]",bronze="[0.66 0.44 0.24]",grey="[0.28 0.32 0.36]",blue="[0.24 0.48 0.75]"}
    for name,colour in pairs(tints) do
        local glass=lit("pane_"..name,"models/debug/debugwhite",{["$translucent"]="1",["$alpha"]=name=="clear" and "0.08" or "0.21",["$color2"]=colour,
            ["$envmap"]="env_cubemap",["$envmaptint"]="[0.10 0.10 0.10]"})
        local path="nlglass/"..name
        source[L.Material(path)],source[L.Lying(path,glass)]=glass,glass
        if name=="clear" then source[L.Rain]=glass end
    end
end
-- Neither flag of the renderer switch tells what is on the screen between the moment Source's picture comes and the one the switch notices, nor between the
-- one it is done with it and the path tracer's first picture. From a change on the runtime itself is asked, until it traces and nobody wants anything else.
local asking,off=0,false
local function shows()
    local status=NativeLoaderRenderer and NativeLoaderRenderer.status
    local active,wanted if status then active,wanted=status() end
    if not active and not wanted and not off and SysTime()>=asking then asking=nil end
    return active==true or wanted==true -- (asked for is enough: it answers for the picture before, and the next one is Source's already)
end
if cvars and cvars.AddChangeCallback then -- (off: a server may make a change wait)
    cvars.AddChangeCallback("nativeloader_rtx",function(_,_,new) asking,off=SysTime()+2,tonumber(new)==0 end,"NLGlass.Look")
end
-- L.Turned(source): told when Source begins to draw the world, and when it ends (debris_grains.lua).
function L.Pass()
    local now=detailed and NativeLoaderDX9Active==true
    if now~=L.source then
        L.source=now
        if now then asking=asking or 0 if not source[L.Crack] then prepare() end L.Forget() end
        if L.Turned then L.Turned(now) end
    end
    L.raster=L.Traced and not now and (NativeLoaderRasterActive==true or asking and shows() or render.GetRenderTarget and render.GetRenderTarget()~=nil) or false
    return L.raster
end
function L.Seen(material)
    if L.source then return source[material] or L.Raster end
    return L.raster and L.Raster or material
end
-- Light, for Source alone: six colours, one for each way a surface may look, that the engine works out for a place, as it does for its models. What is near
-- one another shares a place, 32 units wide: with larger ones what fell into a dark room had the light of the yard before its window. A new one
-- is asked for when it is needed, for a third of a millisecond in a picture; those that are seen again ten times a second while they change, else one after the other,
-- twenty a second, and never more than two in a picture. When one of these has changed, as when a lamp goes out, all others are asked at once, in the time that new
-- ones have. Nothing of this is called while the path tracer draws.
local TIME=.0003
local WAYS={Vector(1,0,0),Vector(-1,0,0),Vector(0,1,0),Vector(0,-1,0),Vector(0,0,1),Vector(0,0,-1)}
local places,known,spent,frame,shining,torch,fresh={},0,0,0,nil,false,false
local moment,first,second,oldest=0 -- the time of the picture; of the places that are due the two that have waited longest, and of all others that one: asked before the next picture
local shone,before,hurry,pace=0,0,0,0 -- how many places have shone in this picture, and in the one before; until when all that are due are asked; when the next of the others is
local visit=0
function L.Forget() fresh,visit=true,visit+1 for _,p in pairs(places) do p[1],p.every=nil,.1 end end -- Source begins: all are asked in its first picture, for the switch has just taken seconds
function L.Place(x,y,z)
    local key=(math.floor(x/32)+4096)+(math.floor(y/32)+4096)*8192+(math.floor(z/64)+2048)*67108864
    local p=places[key]
    if not p then
        if known>=1500 then -- glass has fallen past most of them, and nobody looks at those any more
            for old,q in pairs(places) do if q.at<frame-300 then places[old],known=nil,known-1 end end
            if known>=1000 then places,known={},0 end
        end
        p={x=x,y=y,z=z,till=0,every=.1,last=0,at=0} places[key],known=p,known+1
    end
    return p
end
local function ask(p)
    local from=SysTime()
    local now,at,changed=moment,Vector(p.x,p.y,p.z),not p[1]
    for i=1,6 do
        local c,k=render.ComputeLighting(at,WAYS[i]),i*3-2
        local r,g,b=c.x,c.y,c.z
        changed=changed or math.abs(r-p[k])+math.abs(g-p[k+1])+math.abs(b-p[k+2])>.05
        p[k],p[k+1],p[k+2]=r,g,b
    end
    if changed and p.every>=1 then hurry=now+1 for _,other in pairs(places) do other.till=math.min(other.till,now) end end
    p.every=changed and .1 or p.every*2 p.last,p.till=now,p.every<1 and now+p.every or math.huge
    spent=spent+SysTime()-from
end
-- who: something large that moves (all dice in the air, a car with some on it). It has a light of its own, which follows that of the places it goes through within some
-- tenths of a second: at the edge of each it would jump. When there is no time left for a new place its turn comes later, and until then who has the light it had, and all
-- else that of what was drawn before it. The first of a hook is always asked for: before it there is only pure white.
function L.Shine(p,who)
    if torch or p==shining and not who then return end
    if p.at~=frame then p.at,shone=frame,shone+1 end
    if who and who.visit~=visit then who.visit,who.glow=visit,nil end
    if not p[1] then
        if spent<TIME or not shining and not (who and who.glow) then ask(p) end
    elseif p.till<=moment then
        if moment<hurry and spent<TIME then ask(p)
        elseif p~=first and p~=second then
            if not first or p.till<first.till then first,second=p,first elseif not second or p.till<second.till then second=p end
        end
    elseif not oldest or p.last<oldest.last then oldest=p end
    if who then
        local own=who.glow
        if p[1] and not own then own={unpack(p,1,18)} who.glow=own
        elseif p[1] and who.lit~=frame then local k=math.min(1,FrameTime()*10) for i=1,18 do own[i]=own[i]+(p[i]-own[i])*k end end
        who.lit,p=frame,own or p
    end
    if p==shining or not p[1] then return end
    shining=p
    for i=0,5 do render.SetModelLighting(i,p[i*3+1],p[i*3+2],p[i*3+3]) end
end
-- draw(): everything of one hook, with the light of its places and once more for each flashlight that shines somewhere.
local MOST=4
function L.Lit(draw)
    local now=FrameNumber()
    if now~=frame then
        frame,spent,moment,fresh,before,shone=now,fresh and -1 or 0,RealTime(),false,shone,0
        local a,b=first,second
        if not b and oldest and moment>=pace then b,pace=oldest,moment+math.max(.05,1/math.max(1,before)) end
        first,second,oldest=nil,nil,nil
        if a then ask(a) end if b then ask(b) end
    end
    render.SuppressEngineLighting(true) shining,torch=nil,false
    local ok,why=pcall(draw,false)
    render.SuppressEngineLighting(false) -- whatever happened: the game's models want their own light
    if not ok then error(why,0) end
    torch=true local n=0
    render.RenderFlashlights(function() n=n+1 if n<=MOST then draw(true) end end)
    torch=false
end
-- How bright white powder is there: numbers from 0 to 1 as a colour has them.
function L.Tone(at)
    local c=render.ComputeLighting(at)
    return math.min(1,math.max(0,c.x))^.4545,math.min(1,math.max(0,c.y))^.4545,math.min(1,math.max(0,c.z))^.4545
end
local byName={}
-- What has left its frame: one thin sheet of the same colour (debris_mesh.lua, Build).
local lying={["nlglass/clear"]="lying",["nlglass/green"]="lying_green",["nlglass/bronze"]="lying_bronze",["nlglass/grey"]="lying_grey",["nlglass/blue"]="lying_blue"}
if L.Traced then for name,tag in pairs(lying) do lying[name]=surface(tag) end end
function L.Lying(name,material) return L.Traced and lying[name] or material end
local TINTS={["nlglass/green"]=1,["nlglass/bronze"]=2,["nlglass/grey"]=3,["nlglass/blue"]=4}
function L.Tint(name) return TINTS[name] or 0 end -- of a sheet of tempered glass that the native world draws (grain_view.cpp)
function L.Material(name)
    -- What servers, saves and dupes of before 2026-12-24 name is the game's glass that stood in for ours.
    if L.Traced and name=="models/props_combine/health_charger_glass" or not L.Traced and L.Glass[name] then name=L.Clear end
    local material=byName[name]
    if not material then material=Material(name) byName[name]=material end
    return material
end
-- Eight numbers a vertex to a mesh. The mesh library takes plain numbers: a tenth of what tables of vectors cost.
local MAX=30000
local function pour(o,count,tint)
    local red,green,blue,alpha=255,255,255,255
    if tint then red,green,blue,alpha=tint.r,tint.g,tint.b,tint.a end
    local position,normal,uv,colour,advance=mesh.Position,mesh.Normal,mesh.TexCoord,mesh.Color,mesh.AdvanceVertex
    for i=0,count*8-8,8 do
        position(o[i+1],o[i+2],o[i+3]) normal(o[i+4],o[i+5],o[i+6]) uv(0,o[i+7],o[i+8]) colour(red,green,blue,alpha) advance()
    end
    mesh.End()
end
-- quads: four corners each instead of triangles.
function L.Upload(o,n,tint,quads)
    if n<24 then return end
    local corners=quads and 4 or 3
    local count=math.min(n/8,MAX) count=count-count%corners
    local m=Mesh()
    local ok,why=pcall(mesh.Begin,m,quads and MATERIAL_QUADS or MATERIAL_TRIANGLES,count/corners)
    if not ok then m:Destroy() error(why,0) end -- the driver refuses: no mesh is left behind
    pour(o,count,tint)
    return m
end
function L.Now(o,n) -- quads that are another mesh in the next frame
    mesh.Begin(MATERIAL_QUADS,n/32) pour(o,n/8)
end
-- How thick glass looks: a pane of one unit (2.5 cm, what the game's physics needs) is drawn as thick as window glass is,
-- 7 mm. Who asked the tool for a slab gets a slab.
function L.Half(thickness) return (thickness<=1 and math.max(0.2,thickness*0.28) or thickness-0.72)*0.5 end
local function release(r,name) if r[name] then r[name]:Destroy() r[name]=nil end end
function L.Release(r)
    release(r,"mesh") release(r,"rim") release(r,"wire")
    release(r,"cracks1") release(r,"crush1") release(r,"cracks2") release(r,"crush2")
    r.net=nil
end
local glass,rim,lines={},{},{} -- reused by every build
-- Whether the network of the pane's present state is there; working it out is half of what a hit costs.
function L.Ready(r) return r.net and r.net.revision==r.state.visualRevision and r.net.growth==r.growth or #r.state.cells<40 end
local function network(r)
    local state=r.state
    if r.net and r.net.revision==state.visualRevision and r.net.growth==r.growth then return r.net end
    local cells=state.cells -- tempered glass has one until it lets go: a hit leaves its mark, never a crack
    local net={revision=state.visualRevision,growth=r.growth,cells=cells}
    net.field=S.Field(r.id,state.def.outline,state.impacts)
    if #cells>1 then
        net.px,net.py,net.cracks,net.rims,net.borders=S.Network(net.field,cells,S.Reach(state.impacts,state.def.piece_size,r.growth),state.impacts)
    else net.px,net.py,net.cracks,net.rims,net.borders={},{},{},{},{} end
    -- What of the pane is left: whole as long as nothing is missing, whatever cracks run through it.
    local area=0
    for _,c in ipairs(state.cells) do area=area+NLGlass.Fracture.Area(c.poly) end
    net.whole=math.abs(area-NLGlass.Fracture.Area(state.def.outline))<1
    r.net=net
    return net
end
-- Rain reaches a pane that has open sky before it, on one side or the other. Asked once a pane, and only when it rains.
function L.Exposed(r)
    if r.exposed==nil or r.localOrigin and r.exposedAt~=r.frame.origin then
        r.exposed,r.exposedAt=false,r.frame.origin
        local normal=r.frame.angles:Up()
        if math.abs(normal.z)<0.7 then for side=-1,1,2 do
            local from=r.frame.origin+normal*(side*10)
            local t=util.TraceLine({start=from,endpos=from+Vector(normal.x*side*0.35,normal.y*side*0.35,1)*30000,mask=MASK_SOLID_BRUSHONLY})
            if not t then r.exposed,L.unanswered=nil,true return false end -- none for a while after a map starts: asked again
            if t.HitSky or not t.Hit then r.exposed=true break end
        end end
    end
    return r.exposed
end
-- Drops run down: the picture stands upright in the world, whichever way a pane's own axes point.
local function upright(r,o,n)
    local up=WorldToLocal(r.frame.origin+Vector(0,0,1),angle_zero,r.frame.origin,r.frame.angles)
    local x,y=up.x,up.y
    local l=math.sqrt(x*x+y*y)*L.DROPS
    x,y=x/l,y/l
    for i=0,n-8,8 do
        local px,py=o[i+1],o[i+2]
        o[i+7],o[i+8]=px*y-py*x,-(px*x+py*y)
    end
end
-- The glass and the walls of its holes.
function L.BuildGlass(r)
    local state=r.state
    release(r,"mesh") release(r,"rim") release(r,"wire")
    if r.native or #state.cells==0 or state.all then return end
    local net=network(r)
    local half,count=L.Half(state.def.thickness),0
    if net.whole then
        local points=net.points
        if not points then
            points={} for i,p in ipairs(state.def.outline) do points[i*2-1],points[i*2]=p[1],p[2] end
        end
        count=1 lines[1]={points,#points,{}}
    else
        for _,loop in ipairs(S.Loops(net.px,net.py,net.rims,net.borders)) do
            local points,n,rims=S.LoopLine(net.field,net.px,net.py,loop)
            count=count+1 lines[count]={points,n,rims}
        end
    end
    for _,h in ipairs(state.impacts) do
        if h.kind=="sharp" and state.def.kind~="tempered" and S.Stands(state.cells,h.x,h.y) then count=count+1 lines[count]=S.Hole(h) end
    end
    for i=#lines,count+1,-1 do lines[i]=nil end
    local n,m=S.Sheet(net.field,glass,0,L.Traced and rim or nil,0,lines,half,not net.whole and net or nil)
    -- Only clear glass gets wet: the drops are a material of clear glass, and a green window is to stay green.
    local wet=L.raining and L.Rain and L.Material(r.frame.material)==L.Material("nlglass/clear") and L.Exposed(r)
    if wet then upright(r,glass,n) end
    r.material=wet and L.Rain or L.Material(r.frame.material)
    r.mesh=L.Upload(glass,n) r.rim=L.Upload(rim,m,nil,true)
    if L.Wire and state.def.kind=="wired" then
        -- The net runs across a bullet's hole; what came through as a body took it along.
        local gone=NLGlass.Fracture.Area(state.def.outline)
        for _,c in ipairs(state.cells) do gone=gone-NLGlass.Fracture.Area(c.poly) end
        local k,p=0,{}
        for _,c in ipairs(gone>400 and state.cells or {{poly=state.def.outline}}) do
            local cx,cy=0,0
            for i,q in ipairs(c.poly) do p[i*2-1],p[i*2]=q[1],q[2] cx,cy=cx+q[1]/#c.poly,cy+q[2]/#c.poly end
            k=S.Faces(glass,k,p,#c.poly*2,cx,cy,0.02,L.NET)
        end
        r.wire=L.Upload(glass,k)
    end
end
L.Prepare=network
-- Its cracks: what is laid on the faces, and the white hearts of its impacts. A face is built when somebody first looks at
-- it (r.sides: 1 the front, 2 the back, 3 both): nobody sees what is laid on the other one.
function L.BuildCracks(r)
    local state=r.state
    release(r,"cracks1") release(r,"crush1") release(r,"cracks2") release(r,"crush2")
    r.marked=#state.impacts>0 and not state.all
    if not r.marked then return end
    local net=network(r)
    local face=r.native and (r.frame.depth or state.def.thickness)*0.5 or L.Half(state.def.thickness)
    local height,wide=face+0.015,L.Traced and 1 or 0.09
    local p={}
    for bit=1,2 do if math.floor((r.sides or 1)/bit)%2==1 then
        local side,n,m=bit==1 and 1 or -1,0,0
        for i,c in ipairs(net.cracks) do
            local ax,ay,bx,by=net.px[c[1]],net.py[c[1]],net.px[c[2]],net.py[c[2]]
            local count=S.Line(net.field,ax,ay,bx,by,p,4)
            local loose0,loose1=c[3],c[4]
            if ax>bx or (ax==bx and ay>by) then loose0,loose1=loose1,loose0 end
            n=S.Ribbon(glass,n,p,count,height,i*13.7,i,loose0,loose1,wide,side)
            if n>MAX*8 then break end
        end
        if L.Traced then for _,h in ipairs(state.impacts) do
            if h.kind~="blast" and S.Stands(state.cells,h.x,h.y) then
                local force=math.Clamp(0.75+h.energy/900000,0.8,1.5)
                n=S.Star(glass,n,h,height+0.004,force,side) m=S.Heart(rim,m,h,height+0.012,force,side)
            end
        end end
        r["cracks"..bit]=L.Upload(glass,n,nil,true) r["crush"..bit]=L.Upload(rim,m,nil,true)
    end end
end
if jit and jit.off then for _,f in ipairs({network,upright,L.BuildGlass,L.BuildCracks}) do jit.off(f,true) end end -- see fracture.lua
return L
