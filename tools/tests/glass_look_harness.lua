-- MIT. What broken glass looks like (shape.lua), checked without the game against the fractures of fracture.lua.
local root=assert(arg[1]).."/nlglass/"
local F,S=dofile(root.."fracture.lua"),dofile(root.."shape.lua")
local function def(w,h,kind,size) return {outline={{-w/2,-h/2},{w/2,-h/2},{w/2,h/2},{-w/2,h/2}},thickness=1,strength=1,kind=kind or "annealed",piece_size=size or 8,velocity_transfer=1} end
if arg[2]=="source" then
    -- The panes themselves (client.lua) with real fractures: as the path tracer is given them, and as Source draws them.
    local V={} V.__index=V function Vector(x,y,z) return setmetatable({x=x or 0,y=y or 0,z=z or 0},V) end
    function V.__add(a,b) return Vector(a.x+b.x,a.y+b.y,a.z+b.z) end function V.__sub(a,b) return Vector(a.x-b.x,a.y-b.y,a.z-b.z) end function V.__mul(a,b) return Vector(a.x*b,a.y*b,a.z*b) end
    local up={Up=function() return Vector(1,0,0) end} -- all of them stand across the x axis
    function Angle() return up end function Color(r,g,b,a) return {r=r,g=g,b=b,a=a or 255} end vector_origin,angle_zero,color_white=Vector(),up,Color(255,255,255)
    function LocalToWorld(p,a,o) return o+p,up end function WorldToLocal(p,a,o) return p-o,up end
    local time,frames,log,hooks,convars,late,meshes=10,0,{},{},{},{},{}
    local function say(...) log[#log+1]=table.concat({...}," ") end
    function CurTime() return time end RealTime,SysTime=CurTime,CurTime function FrameNumber() return frames end function FrameTime() return 1/60 end
    function IsValid(v) return type(v)=="table" and v.valid==true end function Entity() end function EyePos() return Vector(0,0,0) end function EyeVector() return Vector(1,0,0) end
    function math.Clamp(v,a,b) return math.max(a,math.min(b,v)) end
    function CreateClientConVar(n,v) convars[n]=convars[n] or {GetBool=function() return v~="0" end,GetFloat=function() return tonumber(v) end,GetInt=function() return tonumber(v) end,GetString=function() return v end} return convars[n] end
    function GetConVar(n) return convars[n] end CreateConVar=CreateClientConVar CreateClientConVar("rtx_glass_show_cracks","1") FCVAR_ARCHIVE,FCVAR_REPLICATED,FCVAR_NOTIFY,MASK_SOLID_BRUSHONLY=1,2,4,8
    game={SinglePlayer=function() return true end} file={Exists=function() return true end} util={AddNetworkString=function() end,TraceLine=function() return {Hit=true} end}
    hook={Add=function(e,n,f) hooks[e]=hooks[e] or {} hooks[e][n]=f end,Remove=function(e,n) if hooks[e] then hooks[e][n]=nil end end} net={Receive=function() end} scripted_ents={IsBasedOn=function() end}
    timer={Simple=function(_,f) late[#late+1]=f end,Create=function() end,Remove=function() end}
    function Material(n) return {name=n} end function CreateMaterial(n,s,p) return {name=n,shader=s,parameters=p} end
    MATERIAL_TRIANGLES,MATERIAL_QUADS=2,7 local making
    mesh={Begin=function(m,_,count) if type(m)=="table" then assert(not making,"one at a time") making=m m.quads=count end end,Position=function() end,Normal=function(x,y,z) assert(math.abs(x*x+y*y+z*z-1)<.01,"a normal: it is lit") end,
        TexCoord=function() end,Color=function() end,AdvanceVertex=function() end,End=function() making=nil end}
    local at,bound function Mesh() local m={Destroy=function(self) assert(not self.gone,"once") self.gone=true end,Draw=function(self) assert(not self.gone and at,"it is there and has its place") say("draw",bound.name,at.x) end} meshes[#meshes+1]=m return m end
    function Matrix() local m={} function m:SetTranslation(p) self.x=p.x end function m:SetAngles() end return m end cam={PushModelMatrix=function(m) at=m end,PopModelMatrix=function() at=nil end}
    local own,cube,torches=true,nil,0
    render={SetMaterial=function(m) bound=m say("bind",m.name) end,SetBlend=function(a) say("blend",a) end,SetColorModulation=function(r) say("colour",r) end,GetRenderTarget=function() end,
        SuppressEngineLighting=function(on) assert(on==own,"on and off in turn") own=not on say("own light",tostring(own)) end,SetModelLighting=function(i,r) assert(not own and i<6,"six colours, of ours only") if i==0 then say("light",r) end end,
        ComputeLighting=function(p,way) say("ask") return Vector(p.x,0,way and way.z or 0) end,RenderFlashlights=function(draw) assert(own,"nothing else shines in its pass") for _=1,torches do say("torch") draw() end end}
    function include(p) return dofile(arg[1].."/"..p) end
    NLGlass={Fracture=F,Shape=S} NLGlass.Config=include("nlglass/config.lua") NLGlass.Geometry=include("nlglass/geometry.lua") NLGlass.Protocol=include("nlglass/protocol.lua") NLGlass.Damage={}
    local L=include("nlglass/look.lua") NLGlass.Sounds={} local C=include("nlglass/client.lua")
    local function frame() time,frames=time+1/60,frames+1 log={} for _,f in pairs(hooks.Think or {}) do f() end for _,f in pairs(hooks.PostDrawTranslucentRenderables or {}) do f(false,false) end local all=late late={} for _,f in ipairs(all) do f() end end
    local function count(what) local n=0 for _,l in ipairs(log) do if l:sub(1,#what)==what then n=n+1 end end return n end
    local function pane(id,x,material,kind,hits)
        local d={outline={{-40,-30},{40,-30},{40,30},{-40,30}},thickness=1,strength=1,kind=kind or "annealed",piece_size=8,velocity_transfer=1}
        local r={id=id,entityIndex=id,frame={origin=Vector(x,0,0),angles=up,material=material},state=F.New(d)}
        for i=1,hits or 0 do F.Apply(r.state,{x=i*9-20,y=i*5-9,energy=150000,kind="sharp",dx=0,dy=0,dz=1,seed=i*77},false,false) end
        assert(not r.state.all) return C.Store(r)
    end
    local cracked=pane(1,200,"nlglass/clear","annealed",2) pane(2,-300,"nlglass/frost") pane(3,420,"nlglass/green","wired",1) pane(4,5000,"nlglass/bronze") for _=1,12 do frame() end
    -- The path tracer has its tags and none of the light's work. (Sun falls through what is behind the eye.)
    local traced=table.concat(log,"\n") assert(count("draw nlglass/clear 200")==1 and count("draw nlglass_crack 200")==1 and count("draw nlglass/frost -300")==1 and count("draw nlglass_wire 420")==1 and count("draw nlglass/bronze 5000")==1,traced)
    for _,none in ipairs({"own","light","ask","torch","draw nlglass_lit"}) do assert(count(none)==0,"nothing of Source's: "..none) end
    -- Source: every pane that one sees, in a lit material and the light of where it stands; a far one without its small things; what is behind the eye is left out.
    NativeLoaderDX9Active=true for _=1,3 do frame() end local seen=table.concat(log,"\n")
    assert(count("own light false")==1 and log[#log]=="own light true","the game's models have their own light again:\n"..seen) assert(count("blend")==0 and count("colour")==0,"neither reaches a mesh")
    for _,l in ipairs(log) do if l:sub(1,4)=="draw" then assert(l:find("nlglass_lit_",1,true),"lit: "..l) end end
    assert(count("draw nlglass_lit_pane_clear 200")==1 and count("draw nlglass_lit_crack 200")==1 and count("draw nlglass_lit_wire 420")==1 and count("draw nlglass_lit_pane_green 420")==1 and count("draw nlglass_lit_pane_bronze 5000")==1,seen)
    assert(count("draw nlglass_lit_frost")==0,"behind the eye") assert(count("light 200")==1 and count("light 420")==1 and count("light 5000")==1,"each in its own light:\n"..seen)
    -- (Which one comes first is of no matter: the light before a draw is that of the pane.)
    local light for _,l in ipairs(log) do light=l:match("^light (.*)") or light local x=l:match("^draw %S+ (.*)") assert(not x or x==light,"in another's light: "..l) end
    -- One on a door that opens has the light of where it goes, and it does not jump.
    local door=C.records[3] door.localOrigin=true frame() door.ox=560 frame() local now for _,l in ipairs(log) do now=tonumber(l:match("^light (.*)")) or now if l:find("draw nlglass_lit_pane_green",1,true) then break end end assert(now>420 and now<480,"on its way: "..now)
    for _=1,60 do frame() end for _,l in ipairs(log) do now=tonumber(l:match("^light (.*)")) or now if l:find("draw nlglass_lit_pane_green",1,true) then break end end assert(math.abs(now-560)<1,"there: "..now) door.ox,door.localOrigin=420,nil for _=1,90 do frame() end
    -- At rest it is asked for once a second.
    for _=1,150 do frame() end local asked=0 for _=1,300 do frame() asked=asked+count("ask") end assert(asked>0 and asked<=3*6*6,"five seconds, three places: "..asked)
    -- Once more for each flashlight, what is near, and without another's light.
    local usual=count("draw") torches=1 frame() local lit=table.concat(log,"\n") assert(count("draw")==usual*2-1 and count("draw nlglass_lit_pane_bronze")==1,"the far one is out of its reach:\n"..lit) local after for _,l in ipairs(log) do if l=="torch" then after=true end assert(not (after and l:sub(1,5)=="light"),"no light but its own") end
    torches=9 frame() assert(count("draw")==usual+4*(usual-1),"four at most") torches=0
    -- An error in the middle: the game's models have their own light in the next picture all the same.
    local draw=cracked.mesh.Draw cracked.mesh.Draw=function() error("injected") end assert(not pcall(frame) and own,"handed back") cracked.mesh.Draw=draw frame() assert(count("draw")==usual,"and all goes on")
    -- One that has gone stays for as long as it is told to, in its light, and then goes.
    cracked.lingers=time+.1 cracked.state.all=true C.QueueBuild(cracked,false) local stays=0 for _=1,20 do frame() stays=stays+count("draw nlglass_lit_pane_clear 200") end assert(stays>=5 and stays<=7,"a tenth of a second: "..stays)
    -- And back: the same calls as before.
    NativeLoaderDX9Active=nil frame() assert(count("draw nlglass/green 420")==1 and count("own")==0 and count("light")==0 and count("ask")==0,"the path tracer's again")
    C.Clear() for _=1,3 do frame() end for _,m in ipairs(meshes) do assert(m.gone,"every mesh is gone") end assert(next(hooks.PostDrawTranslucentRenderables)==nil,"and nobody draws")
    print("panes in Source OK") return
end
local HALF=.14
-- The upper faces' area, and the promise of every triangle: finite, a unit normal, corners clockwise seen from outside.
local function faces(o,n,what)
    assert(n%24==0,what..": whole triangles")
    local area=0
    for i=0,n-24,24 do
        for k=1,24 do assert(o[i+k]==o[i+k] and math.abs(o[i+k])<1e5,what..": finite") end
        for k=0,16,8 do local x,y,z=o[i+k+4],o[i+k+5],o[i+k+6] assert(math.abs(x*x+y*y+z*z-1)<1e-6,what..": unit normal") end
        local ax,ay,az,bx,by,bz=o[i+9]-o[i+1],o[i+10]-o[i+2],o[i+11]-o[i+3],o[i+17]-o[i+1],o[i+18]-o[i+2],o[i+19]-o[i+3]
        local x,y,z=ay*bz-az*by,az*bx-ax*bz,ax*by-ay*bx
        local nx,ny,nz=o[i+4]+o[i+12]+o[i+20],o[i+5]+o[i+13]+o[i+21],o[i+6]+o[i+14]+o[i+22]
        assert(x*nx+y*ny+z*nz<=1e-6,what..": the front is where the light meets it")
        if o[i+6]==1 then area=area+math.sqrt(x*x+y*y+z*z)/2 end
    end
    return area
end
local function halves(o,n) -- quads as the engine cuts them
    local t,k={},0
    for i=0,n-32,32 do for _,c in ipairs({0,1,2,0,2,3}) do for j=1,8 do t[k+j]=o[i+c*8+j] end k=k+8 end end
    return t,k
end
local rnd=F.Generator(5)
local states,cellwise,most,shards,odd=0,0,0,0,0
for run=1,120 do
    local w,h=40+rnd(160),30+rnd(140)
    local st=F.New(def(w,h,nil,({4,8,8,12,16})[rnd(5)+1]))
    for i=1,1+rnd(7) do
        local x,y=(rnd(1000)/1000-.5)*w,(rnd(1000)/1000-.5)*h
        local parts if rnd(4)==0 then parts={} for k=1,1+rnd(7) do parts[k]={x=x+rnd(30)-15,y=y+rnd(50)-25,r=4+rnd(9)} end end
        local pieces=F.Apply(st,{x=x,y=y,energy=100000+rnd(500)*(parts and 8000 or 800),kind=parts and "blunt" or "sharp",parts=parts,dx=0,dy=0,dz=1,seed=1+rnd(2000000000)})
        if st.all then break end
        states=states+1
        local f=S.Field(run*13+7,st.def.outline,st.impacts)
        -- What stands is drawn whole: nothing missing, nothing doubled, whatever the hits left of it.
        local area,round=0,0
        for _,c in ipairs(st.cells) do area=area+F.Area(c.poly) for k,a in ipairs(c.poly) do local b=c.poly[k%#c.poly+1] round=round+math.sqrt((a[1]-b[1])^2+(a[2]-b[2])^2) end end
        local px,py,cracks,rims,borders=S.Network(f,st.cells,S.Reach(st.impacts,st.def.piece_size),st.impacts)
        local lines={} for _,loop in ipairs(S.Loops(px,py,rims,borders)) do lines[#lines+1]={S.LoopLine(f,px,py,loop)} end
        local o,rim={},{}
        local n,r,cells=S.Sheet(f,o,0,rim,0,lines,HALF,{cells=st.cells,px=px,py=py,rims=rims,borders=borders})
        local drawn=faces(o,n,"pane") assert(r%32==0,"rims are quads") do local t,k=halves(rim,r) faces(t,k,"rim") end
        -- An edge is drawn bent, by a third of a unit: of a lone dagger that is a good part.
        assert(math.abs(drawn-area)<=math.max(8,area*.05,round*.2),"what stands is drawn, run "..run.." hit "..i..": "..drawn.." of "..area)
        if cells then cellwise=cellwise+1 end
        most=math.max(most,(n+r)/8)
        -- Every crack hangs together with a hit or a hole: none begins in the middle of nowhere.
        local function on(p,c) -- does the point lie on the stretch?
            local ax,ay,bx,by=px[c[1]],py[c[1]],px[c[2]],py[c[2]]
            local dx,dy=bx-ax,by-ay local l=math.sqrt(dx*dx+dy*dy)
            local t=((px[p]-ax)*dx+(py[p]-ay)*dy)/l
            return t>-.25 and t<l+.25 and math.abs((px[p]-ax)*dy-(py[p]-ay)*dx)/l<.25 -- a crack is drawn wider than that
        end
        local function side(c,p) return (px[c[2]]-px[c[1]])*(py[p]-py[c[1]])-(py[c[2]]-py[c[1]])*(px[p]-px[c[1]]) end
        local function touch(c,d) -- an end of one on the other, or the two cross
            return on(c[1],d) or on(c[2],d) or on(d[1],c) or on(d[2],c) or side(c,d[1])*side(c,d[2])<0 and side(d,c[1])*side(d,c[2])<0
        end
        local held,open={},{}
        for i,c in ipairs(cracks) do
            local at=false
            for _,hit in ipairs(st.impacts) do
                local ax,ay,bx,by=px[c[1]],py[c[1]],px[c[2]],py[c[2]]
                local dx,dy=bx-ax,by-ay local l=dx*dx+dy*dy
                local t=math.max(0,math.min(1,((hit.x-ax)*dx+(hit.y-ay)*dy)/l))
                if (ax+dx*t-hit.x)^2+(ay+dy*t-hit.y)^2<4.1 then at=true end
            end
            for _,e in ipairs(rims) do if touch(c,e) then at=true end end
            if at then held[i]=true open[#open+1]=i end
        end
        while #open>0 do
            local c=cracks[table.remove(open)]
            for i,d in ipairs(cracks) do if not held[i] and touch(c,d) then held[i]=true open[#open+1]=i end end
        end
        for i in ipairs(cracks) do assert(held[i],"a crack begins nowhere, run "..run.." hit "..#st.impacts) end
        -- Shards: the bent outline has the piece's size, and its faces cover it.
        for _,piece in ipairs(pieces) do if piece.area>=4 then
            local points={} local count,cx,cy,fill=S.Outline(f,piece.poly,points)
            local out={} local k=S.Faces(out,0,points,count,cx,cy,HALF,nil,fill)
            local got=faces(out,k,"shard")
            assert(math.abs(got-S.AreaOf(points,count))<=.021*got+.01,"a shard's faces fill its outline")
            shards=shards+1 if piece.area>=8 and (got<piece.area*.6 or got>piece.area*1.5) then odd=odd+1 end
            faces(out,S.Walls(out,0,points,count,HALF,true,0),"shard's edge")
        end end
    end
end
assert(cellwise<states*.06,"most panes are one body of glass: "..cellwise.." of "..states)
assert(odd<shards*.01,"a shard is about as large as its piece: "..odd.." of "..shards)
assert(most<24000,"no pane is more than two uploads: "..most)
-- A hole's rim and the shard that left it are bent alike.
local f=S.Field(9,{{-50,-40},{50,-40},{50,40},{-50,40}},{{x=0,y=0}})
local a,b={},{}
local n=S.Outline(f,{{-20,-20},{20,-25},{15,20}},a) local m=S.Outline(f,{{20,-25},{-20,-20},{0,-39}},b)
local shared=0
for i=1,n,2 do for k=1,m,2 do if math.abs(a[i]-b[k])+math.abs(a[i+1]-b[k+1])<1e-9 then shared=shared+1 end end end
assert(shared>=10,"neighbours share the bent line between them: "..shared)
for i=1,40 do
    local x,y=S.Bend(f,-50+i*2.4,-40) assert(y==-40,"nothing moves on the frame")
end
-- What is laid on a face lies just outside it, looks away from the glass and keeps to its place in the picture: quads, their
-- corners clockwise seen from their own side.
local function laid(o,n,side,what)
    assert(n>0 and n%32==0,what..": whole quads")
    for i=0,n-32,32 do
        local x,y={},{} for k=0,3 do
            x[k],y[k]=o[i+k*8+1],o[i+k*8+2]
            assert(o[i+k*8+3]*side>HALF and o[i+k*8+6]==side,what..": outside its face")
            assert(o[i+k*8+8]>=-1e-9 and o[i+k*8+8]<=1+1e-9,what..": inside the picture")
        end
        for _,t in ipairs({{0,1,2},{0,2,3}}) do
            local a,b,c=t[1],t[2],t[3]
            assert(((x[b]-x[a])*(y[c]-y[a])-(y[b]-y[a])*(x[c]-x[a]))*side<=1e-9,what..": clockwise from its side")
        end
    end
end
for _,side in ipairs({1,-1}) do
    local h={x=3,y=4,seed=77,kind="sharp"}
    local o={} laid(o,S.Star(o,0,h,HALF+.02,1,side),side,"star") o={} laid(o,S.Heart(o,0,h,HALF+.03,1,side),side,"heart")
    for v=0,7 do
        o={} local k=S.Ribbon(o,0,{-10,0,0,1,10,0},6,HALF+.01,0,v,true,false,1,side)
        laid(o,k,side,"ribbon")
        for i=0,k-8,8 do local row=v<4 and v or v+8 assert(o[i+8]>=row/16-1e-9 and o[i+8]<=(row+1)/16+1e-9,"each crack keeps to its row") end
    end
end
print(string.format("glass look OK: %d states, %d drawn cell by cell, at most %d vertices; %d shards",states,cellwise,most,shards))
