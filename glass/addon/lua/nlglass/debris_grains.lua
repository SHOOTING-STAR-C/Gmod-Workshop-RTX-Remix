-- MIT. Loose glass that gives way (ADR 0568): the finest of what breaks (dice, splinters, flakes, powder) as grains of the native
-- world. They fall and come to rest there, feet, crates, bodies, bullets and blasts push them aside, and they are drawn by the path tracer
-- itself. Source reads their poses after the physics step. This file hands them over, tells the world of feet, and turns what it
-- answers into sounds. G.on is false where the module or the renderer is an older one; then the crumbs of before stand in.
local G={on=false,tried=false,busy=false,carried=0,MOST=22000,FEET=24}
local give=CreateClientConVar("rtx_glass_give","100",true,false,"How readily loose glass on the floor gives way, percent: 0 lies still",0,200)
local api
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
-- A completed step can also be displayed by Source. The packet is bounded
-- by the module and uses positions relative to the supplied eye. Keep
-- settled meshes until a physical change or a move to another viewpoint.
local source,previousEye,previousCount,wasMoving,nextUpload
local function discard(parts)
    for _,p in pairs(parts) do p.buffer:Destroy() end
end
local function releaseSource()
    if source then discard(source) end
    source,previousEye,previousCount,wasMoving,nextUpload=nil,nil,nil,nil,nil
    G.visible,G.faces=0,0
end
function G.NeedsSource()
    if not NativeLoaderDX9Active or not G.on or not api.SourceGlassV1 or not lies then return false end
    if not previousEye then return true end
    return (EyePos()-previousEye):LengthSqr()>64*64
end
local function build(data,origin,count,quads)
    local buffer=Mesh()
    local x,y,z=origin.x-1024,origin.y-1024,origin.z-1024
    local bytes,point,normal,uv,colour,advance=string.byte,mesh.Position,mesh.Normal,mesh.TexCoord,mesh.Color,mesh.AdvanceVertex
    mesh.Begin(buffer,quads and MATERIAL_QUADS or MATERIAL_TRIANGLES,count)
    for i=1,#data,10 do
        local a,b,c,d,e,f,g,h,j,k=bytes(data,i,i+9)
        point(x+a/32+b*8,y+c/32+d*8,z+e/32+f*8)
        normal(0,0,1)
        uv(0,g/256+h-128,j/256+k-128)
        colour(255,255,255,255)
        advance()
    end
    mesh.End()
    return buffer
end
-- Each block stays below the Source mesh limit. Keep settled blocks when
-- a second pane breaks instead of uploading the whole floor for every step.
local function upload(previous,data,origin,kind,key,quads)
    if not data or #data==0 then return end
    local stride=quads and 40 or 30
    if #data%stride~=0 or #data>(quads and 1105920 or 288000) then return end
    local limit=quads and 40*4096 or 30*9600
    for i=1,#data,limit do
        local id=key..i
        local chunk=#data<=limit and data or data:sub(i,i+limit-1)
        local count=#chunk/stride
        local was=previous[id]
        if was and was.data==chunk and was.origin==origin then
            source[id],previous[id]=was,nil
        else
            source[id]={buffer=build(chunk,origin,count,quads),kind=kind,data=chunk,origin=origin}
        end
        G.faces=G.faces+count
    end
end
local function readSource(count)
    if not NativeLoaderDX9Active or not api.SourceGlassV1 or (not G.busy and count==0) then
        if source then releaseSource() end
        return
    end
    if not wasMoving and not G.busy and G.carried==0 and previousCount==count and not G.NeedsSource() then return end
    local now=RealTime()
    if G.busy and nextUpload and now<nextUpload then return end
    local origin=previousEye
    if not origin or (EyePos()-origin):LengthSqr()>64*64 then origin=EyePos() end
    local n,pieces,plates,rims,settled=api.SourceGlassV1(origin)
    if n==nil then return end
    local previous=source or {}
    source,previousEye,previousCount,wasMoving={},origin,count,G.busy
    nextUpload=math.max(now,(nextUpload or now)+1/60)
    G.visible,G.faces=n,0
    upload(previous,pieces,origin,"Crumb","air",true)
    upload(previous,settled,origin,"Crumb","rest",true)
    upload(previous,plates,origin,"Craze","pane",false)
    upload(previous,rims,origin,"Edge","edge",false)
    discard(previous)
end
function G.DrawSource()
    if not source then return 0 end
    if not NativeLoaderDX9Active then releaseSource() return 0 end
    local look=NLGlass.Look
    local calls=0
    for _,part in pairs(source) do
        render.SetMaterial(look.Seen(look[part.kind]))
        part.buffer:Draw()
        calls=calls+1
    end
    return calls
end
function G.Read(owner)
    if not G.on then return end
    local events,n
    G.busy,events,n,G.carried=api.ReadGrains()
    G.bears,G.carried=G.carried~=nil,G.carried or 0 -- how many lie on things that may move; a module of before this knows of none
    lies=n>0 or rows>0
    readSource(n)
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
    releaseSource()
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
