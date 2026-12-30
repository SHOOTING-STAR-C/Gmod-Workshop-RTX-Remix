-- MIT. The bodies of the tool "Glass & Optics" (nlglass/optics_shapes.lua), checked without the game.
-- luajit nlglass_optics_harness.lua <glass/addon/lua> shapes                      every body at its least, usual and largest numbers
-- luajit nlglass_optics_harness.lua <glass/addon/lua> dump <shape> [numbers...]   its glass as text, a line a triangle: nine places, nine normals
local root,mode=assert(arg[1],"the add-on's lua folder").."/nlglass/",assert(arg[2],"what to do")
local O=dofile(root.."optics_shapes.lua")
local ffi=require("ffi")
local abs,sqrt,pi,sin,cos,asin,rad=math.abs,math.sqrt,math.pi,math.sin,math.cos,math.asin,math.rad
if mode=="dump" then
    local id,s=assert(arg[3],"which shape"),{}
    for i=4,#arg do s[#s+1]=assert(tonumber(arg[i]),"a number") end
    s=assert(O.Clean(id,#s>0 and s or O.Defaults(id)),"no such shape, or its numbers are wrong")
    for _,part in ipairs(O.Build(id,s)) do if part[1]=="glass" then
        local o=part[2]
        for i=0,part[3]-24,24 do
            local p,q={},{}
            for k=0,16,8 do for j=1,3 do p[#p+1]=string.format("%.9g",o[i+k+j]) q[#q+1]=string.format("%.9g",o[i+k+j+3]) end end
            io.write(table.concat(p," ")," ",table.concat(q," "),"\n")
        end
    end end
    return
end
local single=ffi.new("float[1]")
local function float(v) single[0]=v return single[0] end -- as the mesh keeps it
-- Closed, wound clockwise seen from outside, no triangle without a face, unit normals that look where the triangle looks. Returns volume, area, triangles.
local function sound(o,n,what)
    assert(n%24==0 and n>0,what..": whole triangles")
    local edges,volume,area={},0,0
    local names,count={},0
    local function name(x,y,z)
        local key=string.format("%.9g %.9g %.9g",float(x)+0,float(y)+0,float(z)+0)
        if not names[key] then count=count+1 names[key]=count end
        return names[key]
    end
    for i=0,n-24,24 do
        for k=1,24 do assert(o[i+k]==o[i+k] and abs(o[i+k])<4096,what..": finite") end
        local ax,ay,az,bx,by,bz,cx,cy,cz=o[i+1],o[i+2],o[i+3],o[i+9],o[i+10],o[i+11],o[i+17],o[i+18],o[i+19]
        local ux,uy,uz,wx,wy,wz=bx-ax,by-ay,bz-az,cx-ax,cy-ay,cz-az
        local x,y,z=uy*wz-uz*wy,uz*wx-ux*wz,ux*wy-uy*wx
        local l=sqrt(x*x+y*y+z*z) assert(l>1e-7,what..": a triangle without a face: "..l)
        for k=0,16,8 do
            local nx,ny,nz=o[i+k+4],o[i+k+5],o[i+k+6]
            assert(abs(nx*nx+ny*ny+nz*nz-1)<1e-9,what..": unit normal")
            assert((x*nx+y*ny+z*nz)/l<-.7,what..": clockwise seen from outside, normal and face agree: "..(x*nx+y*ny+z*nz)/l)
        end
        volume=volume-(ax*(by*cz-bz*cy)+ay*(bz*cx-bx*cz)+az*(bx*cy-by*cx))/6 area=area+l/2
        local a,b,c=name(ax,ay,az),name(bx,by,bz),name(cx,cy,cz)
        assert(a~=b and b~=c and a~=c,what..": three places")
        for _,e in ipairs({{a,b},{b,c},{c,a}}) do
            local key=e[1]*1048576+e[2] assert(not edges[key],what..": an edge twice in one direction") edges[key]=true
        end
    end
    for key in pairs(edges) do local b=key%1048576 local a=(key-b)/1048576 assert(edges[b*1048576+a],what..": every edge has the other triangle") end
    return volume,area,n/24
end
-- The true surface: what its normal is at a place, and by how much the place misses it. nil: this face is flat.
local function normalOf(id,s,x,y,z,nz)
    local r=sqrt(x*x+y*y)
    if id=="sphere" then local a=s[1]/2 return x/a,y/a,z/a,sqrt(x*x+y*y+z*z)-a end
    if id=="cylinder" then if abs(nz)>.5 then return end return x/r,y/r,0,r-s[1]/2 end
    if id=="cone" then
        if nz<-.5 then return end
        local a,h=s[1]/2,s[2] local l=sqrt(a*a+h*h)
        return r>0 and h/l*x/r,r>0 and h/l*y/r,a/l,r-a*(h/2-z)/h
    end
    local a,radius,depth,thick,edge=O.Lens(id,s)
    if a then
        if abs(nz)<1e-12 and abs(r-a)<1e-9 then return x/r,y/r,0,r-a end -- the rim (and the edge of half a ball, which looks the same way)
        if id=="planoconvex" then
            if nz<0 then return end
            local c=thick/2-radius return x/radius,y/radius,(z-c)/radius,sqrt(r*r+(z-c)^2)-radius
        end
        local way=nz>0 and 1 or -1
        if id=="biconcave" then local c=way*(thick/2+radius) return -x/radius,-y/radius,(c-z)/radius,sqrt(r*r+(z-c)^2)-radius end
        local c=way*(thick/2-radius) return x/radius,y/radius,(z-c)/radius,sqrt(r*r+(z-c)^2)-radius
    end
end
-- What it holds by the book. (nil: only sound.)
local function volumeOf(id,s)
    local function cap(radius,depth) return pi*depth*depth*(3*radius-depth)/3 end
    if id=="prism" then return s[1]*s[2]*s[2]*sin(rad(s[3]))/2 end
    if id=="box" then return s[1]*s[2]*s[3] end
    if id=="pyramid" then return s[1]^2*s[2]/3 end
    if id=="sphere" then return pi*s[1]^3/6 end
    if id=="cone" then return pi*(s[1]/2)^2*s[2]/3 end
    if id=="cylinder" then return pi*(s[1]/2)^2*s[2] end
    if id=="gem" then return end
    local a,radius,depth,thick,edge=O.Lens(id,s)
    if id=="planoconvex" then return pi*a*a*edge+cap(radius,depth) end
    if id=="biconcave" then return pi*a*a*edge-2*cap(radius,depth) end
    return pi*a*a*edge+2*cap(radius,depth)
end
local ROUND={sphere=true,cone=true,cylinder=true,biconvex=true,biconcave=true,planoconvex=true,magnifier=true}
local function check(id,s,what)
    local parts=O.Build(id,s)
    local triangles=0
    for index,part in ipairs(parts) do
        local volume,_,n=sound(part[2],part[3],what.." "..part[1]) triangles=triangles+n
        assert(n*3<=30000,what..": one mesh object holds "..part[1]..": "..n*3)
        if index==1 then
            assert(part[1]=="glass")
            local true_=volumeOf(id,s)
            if true_ then assert(abs(volume/true_-1)<.004,what..": holds "..volume.." of "..true_) end
            if ROUND[id] then
                local o,worst,off=part[2],0,0
                for i=0,part[3]-8,8 do
                    local x,y,z,nx,ny,nz=o[i+1],o[i+2],o[i+3],o[i+4],o[i+5],o[i+6]
                    local tx,ty,tz,miss=normalOf(id,s,x,y,z,nz)
                    if tx==nil then assert(abs(nz)==1 and nx==0 and ny==0,what..": a flat face has flat normals")
                    elseif tx then worst=math.max(worst,abs(tx-nx),abs(ty-ny),abs(tz-nz)) off=math.max(off,abs(miss)) end
                end
                assert(worst<1e-6 and off<1e-6*s[1]+1e-9,what..": the true surface's normals and places: "..worst.." "..off)
            end
        end
    end
    return triangles
end
if mode=="shapes" then
    for _,shape in ipairs(O.Shapes) do
        local id,cases=shape.id,{{}}
        for _,d in ipairs(shape.sizes) do -- every size at its least, usual and largest, with all others at each of theirs
            local more={}
            for _,c in ipairs(cases) do for _,v in ipairs({d[2],d[3],d[4]}) do local t={unpack(c)} t[#t+1]=v more[#more+1]=t end end
            cases=more
        end
        local most=0
        for _,s in ipairs(cases) do
            local clean=O.Clean(id,s) for i,v in ipairs(s) do assert(clean[i]==v,id..": its own limits are allowed") end
            most=math.max(most,check(id,s,id.." "..table.concat(s," ")))
        end
        print(string.format("%-12s %3d cases, %5d triangles",id,#cases,most))
    end
    print("shapes OK") return
end
error("no such mode: "..mode)
