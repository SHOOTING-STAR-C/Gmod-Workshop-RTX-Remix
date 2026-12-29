-- MIT. Loose glass that gives way (ADR 0568): the finest of what breaks (dice, splinters, flakes, powder) as grains of the native
-- world. They fall and come to rest there, feet, crates, bodies, bullets and blasts push them aside, and they are drawn by the path tracer
-- itself, or by Source from meshes that are made here (ADR 0632). This file hands them over, tells the world of feet, and turns what it
-- answers into sounds. G.on is false where the module or the renderer is an older one; then the crumbs of before stand in.
local G={on=false,tried=false,busy=false,carried=0,MOST=22000,FEET=24}
local give=CreateClientConVar("rtx_glass_give","100",true,false,"How readily loose glass on the floor gives way, percent: 0 lies still",0,200)
local api
local L=NLGlass.Look
local batch,rows={},0
local loops,kicked,lies={},{},false
local stepped=setmetatable({},{__mode="k"}) -- who walked in it, and when
function G.Share() return math.Clamp(give:GetFloat()/100,0,2) end
-- Once, when the native world is there.
function G.Open(world)
    if G.tried then return G.on end
    G.tried,api=true,world
    if type(world.GrainOpen)~="function" then G.reason="the glass module is an older one" return false end
    local ok,why=world.GrainOpen()
    G.on,G.reason=ok==true,why
    L.Pass() G.Turn(L.source)
    return G.on
end
-- One grain. flake: 0 for a die, 1 for a splinter; look: 1 white, 2 green in its depth, 3 a mirror, 4 glitter; gone: seconds
-- until powder is gone, 0 for what falls to the floor. More than 2,048 between two steps are left out.
function G.Put(x,y,z,vx,vy,vz,size,flake,look,longer,gone)
    if rows>=2048 then return end
    local n=rows*11 rows=rows+1
    batch[n+1],batch[n+2],batch[n+3],batch[n+4],batch[n+5],batch[n+6]=x,y,z,vx,vy,vz
    batch[n+7],batch[n+8],batch[n+9],batch[n+10],batch[n+11]=size,flake,look,longer,gone
end
-- Before a step: what is new, from where they are looked at, how long they lie.
function G.Hand(eye,life,amount)
    if not G.on then return end
    if rows>0 then api.GrainAdd(batch,rows) rows=0 G.busy,lies=true,true end
    if G.busy or lies then api.GrainView(eye,life,math.floor(math.min(24000,G.MOST*amount)),G.Share()) end
end
function G.Waiting() return G.on and (rows>0 or G.busy) end
-- What lies grows old while nothing stirs: one step every few seconds, so that it goes when its time is over. Answers how long it lay since the last.
function G.Due()
    local now=CurTime()
    if not lies or now<(G.next or 0) then return false end
    local passed=math.Clamp(now-(G.since or now),0,10) G.since,G.next=now,now+3
    return passed
end
function G.Lies() return G.on and lies end
function G.Under(who) return who~=nil and CurTime()-(stepped[who] or -9)<.4 end
-- After a step: whether they want another one, and what was heard. owner(key): the entity a moving thing's number belongs to.
local function heard(e,owner,now)
    local kind,at,count,mass,key=e[1],Vector(e[2][1],e[2][2],e[2][3]),e[3],e[4],e[5]
    local sounds=NLGlass.Sounds
    if kind==1 then
        local who=owner(key) if IsValid(who) then stepped[who]=now end
        if now<(kicked[key] or 0) or count<5 then return end
        kicked[key]=now+.25
        sounds.Kick(at,count)
    elseif kind==2 then
        local ent=owner(key)
        if not IsValid(ent) then return end
        local l=loops[ent]
        if not l then l={count=0,since=now} loops[ent]=l end
        l.count,l.at,l.mass,l.heard=l.count+count,at,mass,now
    elseif count>=8 then sounds.Spray(at,count,mass>0) end
end
-- What Source draws of it, and only while it draws the world: in RTX G.view is nil and none of this is asked, made or kept. The native world tells one mesh
-- after the other, the most urgent first (glass/native/source_view.cpp): what moves, anew with each step; the plates of a sheet, a dozen as one mesh while they
-- hang and then each once, and where they are; squares of floor and what lies on a thing, once, until something changes there. At rest nothing is asked but
-- whether something has. VERTICES: at most in a sixtieth of a second and in a picture, as a pile's (debris_batches.lua). SHARE: of a picture's time, once what
-- moves is there, from .9 ms (at 144 pictures a second) to 2: a mesh costs time however small it is. PLATES: so many times that for the plates of a sheet, each a mesh
-- of its own that is wanted before it lets go: what comes too late is a hole. MOVES: the part of the corners that what moves may have, always the same one: with more of
-- it in every other picture four hundred dice went on and off as they fell.
G.VERTICES,G.SHARE,G.PLATES,G.MOVES,G.faces=4000,.09,2.5,.6,0
local MOVING,FLOOR,LOAD,WEB,EDGE=1,2,3,4,5
local view
local PART={} -- of the picture: u and v of a quad's four corners. 0 to 7 a side of a die, 8 to 11 a splinter, 12 to 23 a plate's edge
for i=0,23 do
    local left=(i%4)*.25+.06 local right=left+.13
    if i>=8 and i<12 then PART[i]={left,.3,left,.7,right,.7,right,.3}
    else
        local low=i<8 and .06 or .05 local row=i<4 and .125 or i<8 and .875 or ({.125,.5,.875})[math.floor(i/4)-2]
        PART[i]={left,row-low,right,row-low,right,row+low,left,row+low}
    end
end
-- Of grains and edges a quad has 28 bytes: x, y, z of four corners (words, the lower byte first, 32768 is the origin), its normal (128 is zero, 127 one), its part.
local function quads(data,x,y,z,one)
    local bytes,point,normal,uv,advance=string.byte,mesh.Position,mesh.Normal,mesh.TexCoord,mesh.AdvanceVertex
    local high=one*256 x,y,z=x-one*32768,y-one*32768,z-one*32768
    for i=1,#data,28 do
        local a,b,c,d,e,f,g,h,j,k,l,m,n,o,p,q,r,s,t,u,v,w,aa,ab,nx,ny,nz,part=bytes(data,i,i+27)
        nx,ny,nz,part=(nx-128)/127,(ny-128)/127,(nz-128)/127,PART[part]
        point(x+a*one+b*high,y+c*one+d*high,z+e*one+f*high) normal(nx,ny,nz) uv(0,part[1],part[2]) advance()
        point(x+g*one+h*high,y+j*one+k*high,z+l*one+m*high) normal(nx,ny,nz) uv(0,part[3],part[4]) advance()
        point(x+n*one+o*high,y+p*one+q*high,z+r*one+s*high) normal(nx,ny,nz) uv(0,part[5],part[6]) advance()
        point(x+t*one+u*high,y+v*one+w*high,z+aa*one+ab*high) normal(nx,ny,nz) uv(0,part[7],part[8]) advance()
    end
end
-- Of a plate's web 32: x, y in its plane, and u, v in 2048ths.
local function webs(data,one)
    local bytes,point,normal,uv,advance=string.byte,mesh.Position,mesh.Normal,mesh.TexCoord,mesh.AdvanceVertex
    for i=1,#data,8 do
        local a,b,c,d,e,f,g,h=bytes(data,i,i+7)
        point((a+b*256-32768)*one,(c+d*256-32768)*one,0) normal(0,0,1) uv(0,(e+f*256-32768)/2048,(g+h*256-32768)/2048) advance()
    end
end
local SURFACE={[WEB]="Craze",[EDGE]="Edge"} -- all else is a crumb
local function forget(meshes) for i=1,#meshes do G.faces=G.faces-meshes[i].quads G.Retire(meshes[i].mesh) end end
-- Another add-on may have left a mesh of its own open, and then nobody can begin one: what is told is kept for a second, what is drawn stays.
local function make(kind,x,y,z,one,data)
    local n=#data/(kind==WEB and 32 or 28)
    local m=Mesh(L.Seen(L[SURFACE[kind] or "Crumb"])) -- (its corners have what that material asks for and no more)
    if not pcall(mesh.Begin,m,MATERIAL_QUADS,n) then m:Destroy() return end
    if kind==WEB then webs(data,one) else quads(data,x,y,z,one) end
    mesh.End()
    G.faces=G.faces+n
    return {mesh=m,quads=n}
end
local function closed() -- the native world lets go of what it keeps for Source, as soon as no step is under way
    if not view and G.on and api.SourceView(false)~=true then timer.Simple(.1,closed) end
end
function G.Turn(on)
    if on and G.on and api.SourceView then
        if not view then view={floors={},loads={},plates={},moving={},parts={},coming={},air={},slot=0,left=0,told=0,made=0,ms=0,sum=0,peak=0,most=0} end
    elseif view then
        for _,all in ipairs({view.floors,view.loads}) do for _,c in pairs(all) do forget(c) end end
        for _,p in pairs(view.plates) do forget(p.web) forget(p.edge) end
        forget(view.moving) forget(view.parts) forget(view.coming)
        view=nil
        if G.on then closed() end
    end
    G.view=view
end
-- One mesh of what is told, or a part of one. False: it cannot be made now.
local function take(v,kind,key,whole,last,x,y,z,reach,one,data)
    local made=nil
    if #data>0 then
        made=make(kind,x,y,z,one,data)
        if not made then return false end
        made.x,made.y,made.z,made.reach=x,y,z,reach
        v.told,v.made=v.told+made.quads,v.made+1
    end
    if kind==MOVING then
        if made then v.air[key]=v.air[key] or {} made.who=v.air[key] end
        v.parts[#v.parts+1]=made
        if last then forget(v.moving) v.moving,v.parts=v.parts,{} if #v.moving==0 then v.air={} end end
    elseif kind==WEB or kind==EDGE then
        local p=v.plates[key]
        if made and not p and kind==WEB then p={web={},edge={},matrix=Matrix(),x=0,y=0,z=0,reach=reach} v.plates[key]=p end
        if not p then forget({made}) return true end
        if kind==WEB then forget(p.web) p.web={made} else forget(p.edge) p.edge={made} end
        if not made then forget(p.edge) v.plates[key]=nil end -- it is dice now
    else
        v.coming[#v.coming+1]=made
        if last then
            local all=kind==LOAD and v.loads or v.floors
            local old,new=all[key],v.coming v.coming={}
            if old and whole then forget(old) new.light,new.matrix,new.glow,new.visit=old.light,old.matrix,old.glow,old.visit
            elseif old then for i=1,#new do old[#old+1]=new[i] end new=old end
            if #new==0 then all[key]=nil return true end
            -- Drawn or left out as one: a ball round all its parts.
            local first,far=new[1],0
            for i=1,#new do local m=new[i] far=math.max(far,math.sqrt((m.x-first.x)^2+(m.y-first.y)^2+(m.z-first.z)^2)+m.reach) end
            new.reach=far
            if kind==FLOOR then new.x,new.y,new.z=first.x,first.y,first.z
            else -- in its thing's frame: where that is comes with its place
                new.ox,new.oy,new.oz,new.matrix,new.who=first.x,first.y,first.z,new.matrix or Matrix(),new
                if old then new.x,new.y,new.z=old.x,old.y,old.z else new.x,new.y,new.z=first.x,first.y,first.z end
            end
            all[key]=new
        end
    end
    return true
end
-- Where they are now: 34 bytes each, its key and x, y, z in 64ths (four bytes each), and three rows of its turn (words, 32767 is one).
local function place(data,all)
    local bytes=string.byte
    for i=1,#data,34 do
        local a,b,c,d,e,f,g,h,j,k,l,m,n,o,p,q=bytes(data,i,i+15)
        local t=all[a+b*256+c*65536+d*16777216]
        if t then
            local x,y,z=(e+f*256+g*65536+h*16777216-2147483648)/64,(j+k*256+l*65536+m*16777216-2147483648)/64,(n+o*256+p*65536+q*16777216-2147483648)/64
            a,b,c,d,e,f,g,h,j,k,l,m,n,o,p,q=bytes(data,i+16,i+31)
            local r,s=bytes(data,i+32,i+33)
            a,b,c=(a+b*256-32768)/32767,(c+d*256-32768)/32767,(e+f*256-32768)/32767
            d,e,f=(g+h*256-32768)/32767,(j+k*256-32768)/32767,(l+m*256-32768)/32767
            g,h,j=(n+o*256-32768)/32767,(p+q*256-32768)/32767,(r+s*256-32768)/32767
            t.placed=true t.matrix:SetUnpacked(a,b,c,x,d,e,f,y,g,h,j,z,0,0,0,1)
            if t.ox then x,y,z=x+a*t.ox+b*t.oy+c*t.oz,y+d*t.ox+e*t.oy+f*t.oz,z+g*t.ox+h*t.oy+j*t.oz end
            t.x,t.y,t.z,t.light=x,y,z,nil
        end
    end
end
-- Once a picture, while no step is under way. (The clock of the slots never runs ahead of the real one: after some seconds in which nothing moved it had to
-- catch up first, and a whole pane came down unseen.)
function G.Tell()
    local v=view
    if not v then return end
    local now=RealTime()
    if v.rest and now<v.rest then return end
    if not v.open then
        if api.SourceView(true)~=true then return end
        v.open=true
    end
    local changes=api.SourceChanges()
    if changes==v.changes and not v.kept and not (v.again and now>=v.again) then return end
    local from,moving=SysTime(),0
    if now>=v.slot-.002 then
        v.most=math.max(v.most,G.VERTICES-v.left)
        v.slot,v.left=math.min(now+1/60,math.max(now,v.slot+1/60)),G.VERTICES
        moving=math.floor(G.VERTICES/4*G.MOVES)
    end
    v.changes=changes
    local wait=api.SourcePlan(EyePos(),EyeVector(),now,moving)
    v.again=wait and wait>=0 and now+wait or nil
    local most=math.Clamp(FrameTime()*G.SHARE,.0009,.002)
    while v.left>=100 or #v.parts>0 do -- (a plate comes as one; what moves in up to four, of one moment: never the first of them alone)
        local kept=v.kept
        if not kept then kept={api.SourceMesh(math.max(0,math.floor(v.left/4)))} end
        if not kept[1] then break end
        if not take(v,unpack(kept)) then
            v.rest,v.kept=now+1,kept[1]~=MOVING and kept or nil
            forget(v.parts) v.parts={}
            return
        end
        v.kept=nil
        v.left=v.left-#kept[10]/(kept[1]==WEB and 8 or 7)
        if kept[1]~=MOVING and SysTime()-from>(kept[1]==WEB and most*G.PLATES or most) then break end
    end
    if next(v.plates) or next(v.loads) then local plates,loads=api.SourcePlaces() if plates then place(plates,v.plates) place(loads,v.loads) end end
    v.ms=(SysTime()-from)*1000 v.sum,v.peak=v.sum+v.ms,math.max(v.peak,v.ms)
end
-- Whether one is seen, and its light, that of where it is: looked for again when it has moved. torch: once more, for a flashlight, and none reaches farther.
local function seen(c,see,torch)
    if not see.Visible(c,c.reach) then return false end
    if torch then return (c.x-(see.x or 0))^2+(c.y-(see.y or 0))^2+(c.z-(see.z or 0))^2<1200^2 end
    local light=c.light
    if not light then light=L.Place(c.x,c.y,c.z+6) c.light=light end
    L.Shine(light,c.who)
    return true
end
-- The dice first, which hide what is behind them, then the webs of the plates and their edges. see: debris_view.lua.
function G.DrawSource(see,torch)
    local v,calls=view,0
    if not v or G.faces==0 then return 0 end
    render.SetMaterial(L.Seen(L.Crumb))
    for _,c in pairs(v.floors) do if seen(c,see,torch) then for i=1,#c do c[i].mesh:Draw() calls=calls+1 end end end
    for i=1,#v.moving do local m=v.moving[i] if seen(m,see,torch) then m.mesh:Draw() calls=calls+1 end end
    for _,c in pairs(v.loads) do if seen(c,see,torch) then
        cam.PushModelMatrix(c.matrix) for i=1,#c do c[i].mesh:Draw() calls=calls+1 end cam.PopModelMatrix()
    end end
    if next(v.plates)==nil then return calls end
    render.SetMaterial(L.Seen(L.Craze))
    for _,p in pairs(v.plates) do
        p.seen=p.placed and seen(p,see,torch) -- (one that is told before it is needed has no place yet)
        if p.seen then cam.PushModelMatrix(p.matrix) p.web[1].mesh:Draw() cam.PopModelMatrix() calls=calls+1 end
    end
    render.SetMaterial(L.Seen(L.Edge))
    for _,p in pairs(v.plates) do if p.seen and p.edge[1] then
        L.Shine(p.light) cam.PushModelMatrix(p.matrix) p.edge[1].mesh:Draw() cam.PopModelMatrix() calls=calls+1
    end end
    return calls
end
L.Turned=G.Turn
hook.Add("NativeLoaderShaderChanged","NLGlass.Grains",function() L.Pass() end) -- also where no glass is drawn that would notice it: powder has its colour by this
function G.SourceStats(out) -- quads in meshes for Source now; since it draws the world: quads told, meshes made, ms it took last, in all and at most, most corners in a share
    local v=view
    out.source_faces=G.faces
    for name,key in pairs({told="told",meshes="made",ms="ms",sum_ms="sum",peak_ms="peak",most="most"}) do out["source_"..name]=v and v[key] or 0 end
end
function G.Read(owner)
    if not G.on then return end
    local events,n
    G.busy,events,n,G.carried=api.ReadGrains()
    G.bears,G.carried=G.carried~=nil,G.carried or 0 -- how many lie on things that may move; a module of before this knows of none
    lies=n>0 or rows>0
    if view then G.Tell() end
    if not events and next(loops)==nil then return end
    local now=CurTime()
    for _,e in ipairs(events or {}) do heard(e,owner,now) end
    for ent,l in pairs(loops) do -- dice a second, told four times a second
        if not IsValid(ent) or now-l.heard>.6 then NLGlass.Sounds.Plough(ent,0) loops[ent]=nil
        elseif now-l.since>=.25 then
            NLGlass.Sounds.Plough(ent,l.count/(now-l.since),l.mass,l.at) l.count,l.since=0,now
        end
    end
    if #kicked>64 or now>(G.prune or 0) then kicked,G.prune={},now+20 end
end
function G.Clear()
    if view then G.Turn(false) G.Turn(G.on) end
    rows,G.busy,lies,kicked,G.carried=0,false,false,{},0
    for ent in pairs(loops) do NLGlass.Sounds.Plough(ent,0) end loops={}
end
-- The soles of whoever walks there: a small box under each foot, by the bones they are drawn with. Without such bones two that take turns
-- under the body. add(slot, position, angles, half, velocity).
local HALF=Vector(5.2,2.3,2)
local BONES={{"ValveBiped.Bip01_L_Foot","ValveBiped.Bip01_L_Toe0"},{"ValveBiped.Bip01_R_Foot","ValveBiped.Bip01_R_Toe0"}}
local walkers=setmetatable({},{__mode="k"})
local function bone(e,i)
    local m=i and e:GetBoneMatrix(i)
    return m and m:GetTranslation()
end
function G.Feet(e,dt,add)
    local w=walkers[e]
    local model=e:GetModel()
    if not w or w.model~=model then
        w={model=model,way=0,bones={}} walkers[e]=w
        for side=1,2 do w.bones[side]={e:LookupBone(BONES[side][1]),e:LookupBone(BONES[side][2])} end
    end
    local velocity=e:GetVelocity()
    -- (Nobody sees their own feet: whoever looks through their own eyes has the two that take turns, and no bones are set up for it.)
    local hidden=e==LocalPlayer() and not e:ShouldDrawLocalPlayer()
    local yaw=e.EyeAngles and e:EyeAngles().y or e:GetAngles().y
    if velocity:Length2DSqr()>900 then yaw=velocity:Angle().y end
    w.way=w.way+velocity:Length2D()*dt
    for side=1,2 do
        local bones=w.bones[side]
        local ankle=not hidden and bone(e,bones[1])
        local at,turn
        if ankle and ankle:DistToSqr(e:GetPos())<120^2 then
            local toe=bone(e,bones[2])
            turn=toe and toe:DistToSqr(ankle)>4 and Angle(0,(toe-ankle):Angle().y,0) or Angle(0,yaw,0)
            at=ankle+turn:Forward()*2.6 at.z=ankle.z-2.2
        else -- one stands while the other goes ahead, a stride of 34 units
            turn=Angle(0,yaw,0)
            local phase=(w.way/68+side*.5)%1
            local ahead=phase<.5 and phase*68-17 or 17-(phase-.5)*68
            at=e:GetPos()+turn:Forward()*(velocity:Length2DSqr()>900 and ahead or 0)+turn:Right()*(side==1 and -4 or 4)
            at.z=at.z+2+(phase<.5 and velocity:Length2DSqr()>900 and math.sin(phase*2*math.pi)*1.6 or 0)
        end
        local last=w[side]
        local moved=last and dt>0 and at:DistToSqr(last)<60^2 and (at-last)*(1/dt) or Vector()
        w[side]=at
        add(90+side,at,turn,HALF,moved)
    end
end
return G
