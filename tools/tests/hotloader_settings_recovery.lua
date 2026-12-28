-- Production Life, body sound and EEER adapters in a new Lua environment for each map.
-- Only engine globals and the voice list are stand-ins. Data is copied on read and write.
local folder,case=arg[1],arg[2]
local function copy(t)
 if type(t)~='table' then return t end
 local b={} for k,v in pairs(t) do b[k]=copy(v) end return b
end
local function check(actual,expected,note)
 if actual~=expected then error(note..' expected '..tostring(expected)..', got '..tostring(actual),2) end
end
local function none() end
local function no() return false end
local function map(server,data,old,voices,native)
 local env=setmetatable({SERVER=server,CLIENT=not server},{__index=_G})
 env._G=env
 local callbacks,vars,events,work={},{},{},{}
 env.FCVAR_REPLICATED,env.CONTENTS_WATER=8192,32
 env.bit=require('bit')
 for i,k in ipairs({'CRUSH','BULLET','SLASH','BURN','VEHICLE','FALL','BLAST','CLUB','SHOCK','ENERGYBEAM','SLOWBURN','PLASMA','AIRBOAT','BLAST_SURFACE','BUCKSHOT','SNIPER'}) do env['DMG_'..k]=2^(i-1) end
 env.math=setmetatable({Clamp=function(v,a,b) return math.max(a,math.min(v,b)) end,
  Round=function(v,n) local p=10^(n or 0) return math.floor(v*p+.5)/p end},{__index=math})
 env.isstring=function(v) return type(v)=='string' end
 env.istable=function(v) return type(v)=='table' end
 env.isfunction=function(v) return type(v)=='function' end
 env.isnumber=function(v) return type(v)=='number' end
 env.IsValid=no env.isentity=no env.LocalPlayer=none env.ErrorNoHalt=error
 env.MsgN=none
 env.CurTime=function() return 1 end env.Vector=function(x,y,z) return {x=x,y=y,z=z} end
 env.game={SinglePlayer=function() return true end}
 local sending
 env.broadcasts={}
 env.net={Receive=none,
  Start=function(name) assert(server and not sending) sending={name=name} end,
  WriteBool=function(value) assert(sending and type(value)=='boolean') sending[#sending+1]=value end,
  Broadcast=function() assert(sending) env.broadcasts[#env.broadcasts+1]=sending sending=nil end}
 env.player={GetAll=function() return {} end,GetHumans=function() return {} end}
 env.hook={Add=function(k,id,f) events[k]=events[k] or {} events[k][id]=f end,
   Remove=function(k,id) if events[k] then events[k][id]=nil end end,GetTable=function() return events end,
   Run=function(k,...) for _,f in pairs(events[k] or {}) do local r=f(...) if r~=nil then return r end end end}
 env.timer={Simple=function(_,f) table.insert(work,f) end,Create=function(id,_,_,f) work[id]=f end,
   Exists=function(id) return work[id]~=nil end,Remove=function(id) work[id]=nil end}
 env.flush=function() local q=work work={} for _,f in pairs(q) do f() end end
 env.util={JSONToTable=function(v) if type(v)=='table' then return copy(v) end end,TableToJSON=copy,AddNetworkString=none}
 -- This fixture refuses writes to the original add-ons.
 local function put(k,v) assert(k:find('^mmd_hotloader/'),'unexpected write to '..k) data[k]=copy(v) end
 env.file={Read=function(k) return data[k] end,Write=put,Delete=put,Exists=function(k) return data[k]~=nil end,CreateDir=none}
 env.CreateConVar=function(k,default,_,_,lo,hi)
  if vars[k] then return vars[k] end
  local c={value=tostring(default)}
  function c:GetString() return self.value end
  function c:GetBool() return tonumber(self.value)~=0 end
  function c:GetFloat() return tonumber(self.value) end
  function c:GetInt() return math.floor(tonumber(self.value)) end
  function c:GetMin() return lo end
  function c:GetMax() return hi end
  function c:GetDefault() return tostring(default) end
  function c:SetString(v)
   local prev=self.value
   self.value=tostring(v)
   if prev~=self.value then for _,f in pairs(callbacks[k] or {}) do f(k,prev,self.value) end end
  end
  vars[k]=c return c
 end
 env.CreateClientConVar=function(k,default,_,_,help,lo,hi) return env.CreateConVar(k,default,nil,help,lo,hi) end
 env.GetConVar=function(k) return vars[k] end
 env.cvars={AddChangeCallback=function(k,f,id) callbacks[k]=callbacks[k] or {} callbacks[k][id]=f end,
  RemoveChangeCallback=function(k,id) if callbacks[k] then callbacks[k][id]=nil end end}
 env.RunConsoleCommand=function(k,v) assert(vars[k],k):SetString(v) end
 if old then
  env.RPE_RegisterSpawnedRagdollSupport,env.RPE_ConfirmRagdollOrigin,env.RPE_ASKS_OWNER=none,none,1
  for k,v in pairs(old) do env.CreateConVar(k,v) end
 end
 env.mmdhl={native=native or {},Characters=function() return {} end,AnyCharacter=no,IsCarrierModel=function(p) return p:find('^models/mmd/')~=nil end}
 if voices then env.NLSounds={Voices={List=function() return voices end}} end
 env.include=function(p) local f=assert(loadfile(folder..'/'..p:match('^mmdhl/(.+)$'))) return setfenv(f,env)() end
 env.include('mmdhl/life.lua')
 env.include('mmdhl/life_sound.lua')
 return env,env.mmdhl.life
end
local hostFile='mmd_hotloader/life_server.json'
local clientFile='mmd_hotloader/life_client.json'
local eeerFile='mmd_hotloader/life_eeer.json'
local choicesFile='mmd_hotloader/life_characters.json'
local function set(e,k,v) e.RunConsoleCommand('mmdhl_life_'..k,tostring(v)) e.flush() end
local tests={}
function tests.silent()
 local a,b,c=('a'):rep(64),('b'):rep(64),('c'):rep(64)
 local one,two,three='models/mmd/aaa1/same.mdl','models/mmd/bbb2/same.mdl','models/mmd/ccc3/same.mdl'
 local data={
  ['eeer_injury_voice/assignments.json']={[one]={persona='first',at=5},[two]={persona='second',at=12}},
  ['eeer_injury_voice/overrides.json']={[one]={bank='none'},[three]={bank='none'}},
  [choicesFile]={version=1,characters={[c]={voice='second',temper='brave',own=true}}}
 }
 local voices={{id='first',gender='female'},{id='second',gender='female'}}
 local e,life=map(true,data,nil,voices)
 check(e.mmdhl.lifeVoices.Before(one),'none','real voice adapter')
 check(life.ChoiceOf(a,'female',one).voice,'none','explicit silent override')
 check(life.ChoiceOf(b,'female',two).voice,'second','different path same name')
 check(life.ChoiceOf(c,'female',three).voice,'second','own voice wins')
 check(life.ChoiceOf(c,'female',three).temper,'brave','own temper wins')
 check(life.Choose(b,'voice','first'),true,'choose replacement')
 e.flush()
 e,life=map(true,data,nil,voices)
 check(life.ChoiceOf(a,'female',one).voice,'none','silence after reload')
 check(life.ChoiceOf(b,'female',two).voice,'first','manual voice after reload')
 check(life.ChoiceOf(c,'female',three).voice,'second','existing choice after reload')
 local quiet=map(true,data)
 check(quiet.mmdhl.lifeVoices.Before(one),'none','silence without bank')
end
function tests.preassigned()
 local asset=('a'):rep(64)
 local model='models/mmd/aaaa/same.mdl'
 local manual='eeer_injury_voice/overrides.json'
 local actors={{id='first',gender='female'},{id='second',gender='female'}}
 local function fixture(choice,override)
  return {[choicesFile]={version=1,characters={[asset]=choice}},[manual]={[model]=override}}
 end
 local data=fixture({voice='first',temper='gentle'},{bank='none'})
 local e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,'none','silence supersedes an old automatic assignment')
 e.flush()
 check(data[choicesFile].characters[asset].voice,'none','adopted silence saved')
 check(life.Choose(asset,'voice','second'),true,'explicit voice')
 -- A map change immediately after the click must not lose the choice.
 e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,'second','manual voice survives instant map change')
 check(life.Choose(asset,'voice',nil),true,'explicit return to automatic')
 e,life=map(true,data,nil,actors)
 local auto=life.ChoiceOf(asset,'female',model).voice
 assert(auto=='first' or auto=='second','explicit reset must not reapply old silence')
 e.flush()
 e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,auto,'reset survives reload')
 data=fixture({voice='first',temper='brave',own=true},{bank='none'})
 e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,'first','ambiguous old own flag preserved')
 check(life.Choose(asset,'temper','shy'),true,'old choice receives a new temper')
 e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,'first','old ownership remains after temper edit')
 data=fixture({voice='first',temper='brave'},{bank='female',persona='second'})
 e,life=map(true,data,nil,actors)
 check(life.Choose(asset,'temper','gentle'),true,'a new temper choice does not claim an automatic voice')
 e,life=map(true,data,nil,actors)
 local c=life.ChoiceOf(asset,'female',model)
 check(c.voice,'second','prior exact manual selection beats automatic')
 check(c.temper,'gentle','voice transfer preserves temper')
 e.flush()
 data[manual][model]={bank='none'}
 e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,'second','legacy choices transfer only once')
 data=fixture({voice='none',temper='shy'},{bank='female',persona='first'})
 e,life=map(true,data,nil,actors)
 check(life.ChoiceOf(asset,'female',model).voice,'none','existing Life silence wins')
 data[choicesFile]={version=3,characters={},reserved=true}
 e,life=map(true,data,nil,actors)
 life.Choose(asset,'voice','second')
 e.flush()
 check(data[choicesFile].reserved,true,'future choices file intact')
end
function tests.names()
 local a,b='models/mmd/aaa1/same.mdl','models/mmd/bbb2/same.mdl'
 local data={
  ['eeer_injury_voice/assignments.json']={[a]={persona='first',at=5},[b]={persona='second',at=12}},
  ['eeer_body_impact/skin_models.json']={[a]='bare',[b]='clothed'}
 }
 local e=map(true,data,nil,{{id='first'},{id='second'}})
 local voice,skin=e.mmdhl.bodySound.Before(a)
 check(voice,'first','exact older assignment') check(skin,'bare','exact older skin')
 voice,skin=e.mmdhl.bodySound.Before(b)
 check(voice,'second','exact newer assignment') check(skin,'clothed','exact newer skin')
end
function tests.sliders()
 local host,life=map(true,{})
 set(host,'reactions',1)
 check(life.Number('reactions'),1,'new passive value')
end
function tests.roundtrip()
 for _,name in ipairs({'breath','reactions','twitch'}) do
  local server=name~='breath'
  local data={}
  local e,life=map(server,data)
  for _,value in ipairs({0,1,50,100,150,200}) do
   if value<=e.GetConVar('mmdhl_life_'..name):GetMax() then
    set(e,name,value)
    check(life.Number(name),value,name..' entered '..value)
    e,life=map(server,data)
    check(life.Number(name),value,name..' loaded '..value)
   end
  end
 end
end
function tests.legacy()
 for _,name in ipairs({'breath','reactions'}) do
  local server=name~='breath'
  local path=server and hostFile or clientFile
  for _,old in ipairs({0,1,33}) do
   local data={[path]={['mmdhl_life_'..name]=old}}
   local e,life=map(server,data)
   check(life.Number(name),old==1 and 100 or old,'legacy '..name..' at '..old)
   set(e,name,37)
   set(e,name,1)
   e,life=map(server,data)
   check(life.Number(name),1,'new one after migrating '..name)
   set(e,name,100)
   check(data[path],nil,'no settings file at defaults')
  end
 end
end
function tests.motion()
 local e,life=map(true,{})
 for _,value in ipairs({0,50,100,150,200}) do
  set(e,'reactions',value)
  local m=life.model.New(7,1,0)
  m.state='dead'
  local a={s=.72,k=.84}
  life.Struck(m,a,'hit','legL',1,false)
  check(a.k,.84*(value/100),'response at '..value)
  check(a.s,math.min(1,.72*(value/100)),'normalized hit at '..value)
 end
end
function tests.volley()
 local e,life=map(true,{})
 local K=life.model
 local m=K.New(8,1,0) m.state='going'
 local function hit(t,s,part,wet)
  local a={s=s}
  life.Struck(m,a,'hit',part or 'chest',t,wet)
  return a
 end
 hit(1,.5) hit(1.3,.4) hit(1.4,.5)
 local first=K.Due(m,1.4)
 check(first and first.v,'puff2','overdue earlier volley survives merged next volley')
 check(K.Due(m,1.55),nil,'next volley delayed')
 local nextPuff=K.Due(m,1.71)
 assert(nextPuff and nextPuff.v and nextPuff.vs<first.vs,'less air on follow-up')
 check(K.Due(m,1.8),nil,'one response per volley')
 hit(10,.5) local submerged=hit(10.15,.6,'chest',true)
 check(submerged.bubbles,'mouth','underwater response')
 check(K.Due(m,11),nil,'no delayed dry sound after submerged hit')
 -- A second event must not put back the air spent by a separate pressure or landing.
 local other=K.New(9,1,0) other.state='going'
 life.Struck(other,{s=.5},'hit','chest',1,false)
 life.Struck(other,{s=.55},'press','chest',1.05,false)
 local remaining=K.Lungs(other,1.1)
 life.Struck(other,{s=.6},'hit','chest',1.1,false)
 assert(other.lungs.v<=remaining+1e-6,'follow-up restored spent air '..remaining..' to '..other.lungs.v)
 local function volume(percent)
  set(e,'reactions',percent)
  local dead=K.New(23,1,0) dead.state='dead'
  local a={s=.48}
  life.Struck(dead,a,'hit','chest',1,false)
  local puff=K.Due(dead,1.4)
  return a.air,puff and .12+.88*puff.vs or 0
 end
 local full,loud=volume(100)
 local half,soft=volume(50)
 assert(math.abs(half-.5*full)<1e-6,'the slider must scale air once')
 assert(math.abs(soft-.5*loud)<1e-6,'half strength must not drop an audible response')
end
function tests.explicit()
 local data={}
 local host,life=map(true,data)
 set(host,'weight',132) set(host,'weight',100)
 check(data[hostFile],nil,'global defaults stay unarchived')
 host,life=map(true,data,{sv_rpe_ragdoll_phys_reference_mass=114})
 host.hook.Run('InitPostEntity')
 check(life.Number('weight'),100,'explicit return to default before EEER appears')
end
function tests.migration()
 local data={
  [hostFile]={mmdhl_life_weight=204,mmdhl_life_float=50,mmdhl_life_dying=180,mmdhl_life_out=120},
  [eeerFile]={version=1,eeer=true,after=true,active=true,took={mmdhl_life_lasting=161}}
 }
 local installed={
  sv_rpe_ragdoll_phys_reference_mass=114,sv_rpe_ragdoll_phys_buoyancy=.1,mmdhl_active_ragdoll_pain_time=45,
  sv_rpe_grip_enable=0,sv_rpe_twitch_enable=0,sv_rpe_wound_grab_enable=0,sv_rpe_death_stiff_enable=0,
  sv_rpe_muscle_reflex_enabled=1,sv_rpe_death_motion_enable=1,
  sv_rpe_totaldmg_disable_enable=1,sv_rpe_totaldmg_disable_threshold=1,sv_rpe_damage_scale=10,
 }
 local host,life=map(true,data,installed)
 host.hook.Run('InitPostEntity')
 for name,want in pairs({weight=204,float=50,dying=180,out=120,lasting=100,mortal=100,passive_after=0,grip=0,
  organic=0,guard_wound=0,death_stiff=0,reflex=1,death_motion=1}) do
  check(life.Number(name),want,'upgrade '..name)
 end
 check(data[eeerFile].took.mmdhl_life_lasting,161,'historical record')
 set(host,'grip',1) set(host,'reflex',0) set(host,'passive_after',1)
 host,life=map(true,data,installed)
 host.hook.Run('InitPostEntity')
 check(life.Number('grip'),1,'retained grip')
 check(life.Number('reflex'),0,'retained reflex')
 check(life.Number('passive_after'),1,'retained threshold')
 check(life.Number('mortal'),100,'threshold never changes mortality')
end
function tests.values()
 -- The same settings must reach clients which do not get a convar callback.
 do
  local host=map(true,{})
  for i,on in ipairs({0,1}) do
   set(host,'npcs',on)
   local packet=host.broadcasts[#host.broadcasts]
   check(packet.name,'MMDHL.BodyHere','existing group channel')
   check(#packet,3,'sound and two live groups')
   check(packet[1],false,'fixture with no sound bank')
   check(packet[2],on~=0,'NPC sounds group')
   check(packet[3],true,'corpse sounds unaffected')
  end
  set(host,'corpses',0)
  local last=host.broadcasts[#host.broadcasts]
  check(last[2],true,'NPC sounds unaffected')
  check(last[3],false,'corpse group released')
 end
 for _,server in ipairs({true,false}) do
  local data={}
  local path=server and hostFile or clientFile
  local env,life=map(server,data)
  local definitions=server and life.SETTINGS or life.CLIENT_SETTINGS
  for _,d in ipairs(definitions) do
   local name=d[1]
   if name~='mmdhl_life' then
    local short=name:sub(#'mmdhl_life_'+1)
    for _,value in ipairs({d[3],d[4]}) do
     env.RunConsoleCommand(name,tostring(value))
     env.flush()
     env,life=map(server,data)
     check(life.Number(short),value,name..' boundary')
    end
    env.RunConsoleCommand(name,d[2])
   end
  end
  check(data[path],nil,'all defaults removed')
 end
 local data={[hostFile]={mmdhl_life_reactions=1,version=2,extra='preserved'}}
 local env,life=map(true,data)
 check(life.Number('reactions'),1,'explicit version two')
 set(env,'weight',208)
 check(data[hostFile].extra,'preserved','unrecognized settings kept')
 check(data[hostFile].version,2,'data carries the new version')
 data[hostFile]={version=3,unknown=55}
 env,life=map(true,data)
 set(env,'weight',130)
 check(data[hostFile].version,3,'newer schema not overwritten')
 check(data[hostFile].mmdhl_life_weight,nil,'newer settings left intact')
 data[hostFile]='incomplete data'
 env,life=map(true,data)
 set(env,'weight',125)
 check(data[hostFile],'incomplete data','an unreadable file is never replaced')
end
function tests.eyes()
 local previous={
  sv_rpe_ragdoll_passive_eye_enable=1,sv_rpe_ragdoll_passive_eye_mode='up',
  sv_rpe_ragdoll_passive_eye_up_amount=.75,sv_rpe_ragdoll_passive_iris_max_up=.45,
  sv_rpe_ragdoll_passive_iris_min_open=.2,sv_rpe_ragdoll_passive_eye_transition_time=1.7,
  sv_rpe_ragdoll_passive_hit_eye_strength=.6,sv_rpe_ragdoll_passive_hit_eye_hold=1.5,
  sv_rpe_ragdoll_passive_hit_mouth_min=.33,sv_rpe_ragdoll_passive_hit_mouth_max=.9,
 }
 local data={[hostFile]={mmdhl_life_passive_roll=25}}
 local host,life=map(true,data,previous)
 host.hook.Run('InitPostEntity')
 for key,want in pairs({eyes=2,up=45,open=20,settle=1700,roll=25,hold=1500,mouth_min=33,mouth_max=90}) do
  check(life.Number('passive_'..key),want,'eye and jaw migration '..key)
 end
 previous.sv_rpe_ragdoll_passive_eye_enable=0
 host,life=map(true,{},previous)
 host.hook.Run('InitPostEntity')
 check(life.Number('passive_eyes'),0,'eye opt-out')
 host,life=map(true,{}, {sv_rpe_ragdoll_passive_eye_mode='up',sv_rpe_ragdoll_passive_eye_up_amount=.65})
 host.hook.Run('InitPostEntity')
 check(life.Number('passive_eyes'),1,'unchanged EEER defaults do not force a single gaze')
 host,life=map(true,{}, {sv_rpe_ragdoll_passive_hit_enable=0})
 host.hook.Run('InitPostEntity')
 check(life.Number('passive_face'),0,'preserve facial opt-out')
 check(life.Number('reactions'),100,'facial opt-out must not disable physical movement')
 check(life.Number('passive_eyes'),1,'resting eye motion stays independent')
 host,life=map(true,{[hostFile]={mmdhl_life_reactions=150}},{sv_rpe_ragdoll_passive_enable=0})
 host.hook.Run('InitPostEntity')
 check(life.Number('passive_face'),0,'overall opt-out includes face')
 check(life.Number('passive_eyes'),0,'overall opt-out includes gaze')
 check(life.Number('reactions'),150,'existing player value preserved')
 host,life=map(true,{[hostFile]={mmdhl_life_reactions=0},[eeerFile]={version=1,after=true,took={mmdhl_life_reactions=0}}},
   {sv_rpe_ragdoll_passive_hit_enable=1})
 host.hook.Run('InitPostEntity')
 check(life.Number('reactions'),0,'earlier broad opt-out preserved')
 check(data[hostFile].mmdhl_life_passive_roll,25,'the first test case retained its own save')
end
function tests.wire()
 local e,life=map(true,{})
 local n={}
 local function write(v,bits) n[#n+1]={v,bits} end
 local function read(bits) local a=table.remove(n,1) assert(a and a[2]==bits,'wire width') return a[1] end
 e.net.WriteUInt,e.net.WriteBool,e.net.ReadUInt,e.net.ReadBool=write,write,read,read
 local last=0
 for _,percent in ipairs({0,1,50,100,150,200}) do
  set(e,'reactions',percent)
  local m=life.model.New(7,1,0) m.state='going'
  local hit={ev='hit',s=.48,k=.5,ent={EntIndex=function() return 9 end}}
  life.Struck(m,hit,'hit','chest',1,false)
  life.WriteEvent(hit)
  local got=life.ReadEvent()
  check(#n,0,'no extra network fields')
  check(got.s>last,percent>0,'distinct reaction at '..percent..'%')
  check(hit.k,.5*percent/100,'movement scales at '..percent..'%')
  if percent==1 then
   check(got.s,1/31,'one percent uses the first wire step')
   assert(hit.air and hit.air<.01,'tiny reactions cannot expel a full breath')
   check(life.model.Due(m,1.4),nil,'inaudible movement stays silent')
  end
  last=got.s
 end
end
function tests.clamp()
 local e,life=map(true,{}, {})
 e.RPE_ASKS_OWNER=nil
 local source,body,ordinary={},{},{}
 life.Owns=function(ent) return ent==source or ent==body end
 local calls,steer=0,0
 local function original() calls=calls+1 end
 e.hook.Add('CreateEntityRagdoll','RPE_VelClamp_Register',original)
 e.hook.Add('CreateEntityRagdoll','RPE_Transition_MapRagdoll',function() steer=steer+1 end)
 life.eeer.Wrap()
 e.hook.Run('CreateEntityRagdoll',source,ordinary)
 e.hook.Run('CreateEntityRagdoll',ordinary,body)
 e.hook.Run('CreateEntityRagdoll',ordinary,ordinary)
 check(calls,1,'only ordinary corpse clamped by older EEER')
 check(steer,3,'steering hook stays in place')
 e.RPE_ASKS_OWNER=1
 e.hook.Run('OnReloaded')
 check(e.hook.GetTable().CreateEntityRagdoll.RPE_VelClamp_Register,original,'clamp restored with owner-aware EEER')
 check(next(life.eeer.held),nil,'no stale legacy guards')
end
function tests.injury()
 for _,eeer in ipairs({false,true}) do
  local e,life=map(true,{},eeer and {} or nil)
  local actor,other={},{}
  life.Owns=function(ent) return ent==actor end
  local function line(ent) return e.hook.Run('EntityEmitSound',{Entity=ent}) end
  local key='EEER_InjuryVoice_MuteDefaultPain'
  local original=assert(loadstring('return function(data) return false end','@lua/eeer_injury_voice/sv_injury_voice.lua'))()
  e.hook.Add('EntityEmitSound',key,original)
  e.hook.Run('InitPostEntity')
  check(line(actor),nil,'owned original pain allowed even when the voice bank is missing')
  check(e.hook.Run('EEERInjuryVoiceShouldPlay',actor),false,'legacy replacement vetoed')
  check(line(other),false,'ordinary NPC keeps original EEER decision')
  life.eeer.Unwrap()
  check(e.hook.GetTable().EntityEmitSound[key],original,'old hook restored')
  local external=function() return 'external' end
  e.hook.Add('EntityEmitSound',key,external)
  life.eeer.Wrap()
  check(e.hook.GetTable().EntityEmitSound[key],external,'unrelated hook with the same key stays untouched')
 end
end
function tests.page()
 local game={sv_rpe_totaldmg_disable_enable=1,sv_rpe_totaldmg_disable_threshold=1,sv_rpe_damage_scale=10}
 local saved,applied={},nil
 local native={LifeVersion=function() return 6 end,LifeProfile=function(_,style) applied=style return true end}
 local e,life=map(false,saved,game,{{id='one',gender='female'}},native)
 local host=true
 local actor={IsListenServerHost=function() return host end}
 e.game.SinglePlayer=no
 e.IsValid=function(ent) return ent==actor end
 e.LocalPlayer=function() return actor end e.RealTime=e.CurTime
 e.mmdhl.L=function(key) return key end
 e.properties={Add=none}
 e.Color=function() return 0 end
 life.Aimed=function() return actor end
 local asset=('a'):rep(64)
 life.here[actor]={voiceAt=1,temper=1,asset=asset,ent=actor,on=true,instance=2}
 local edited=false
 local styles=life.FaceProfiles()
 for i,name in ipairs({'default','dynamic','wince','grit','gasp','shout','subtle','expressive'}) do
  check(styles[i][2],name,'profile option') check(styles[i][1],'life.profile.'..name,'localized profile')
 end
 life.FaceEditor=function(ent) edited=ent==actor end
 local played={}
 life.voice.Sample=function(ent,id,moment)
  assert(ent==actor and id=='one')
  played[#played+1]=moment
  return true,'sample'
 end
 local rows={}
 local function row(label)
  local p={choices={},SetEnabled=function(self,on) self.enabled=on end,SetText=none,SetValue=none,
   SetTooltip=none,SetAlpha=none,SetDefaultValue=none,SetCursor=none,SetFont=none,GetFont=none,
   SetTextColor=none,Add=function() return row() end,IsMenuOpen=no}
  function p:AddChoice(text,value) self.choices[#self.choices+1]=value end
  function p:SetConVar(k) self.name=k end
  if label then rows[label]=p end
  return p
 end
 local ui={advanced=none,main=none,text=none,status=row,combo=row,number=row,check=row,
  action=function(label,click) local p=row(label) p.DoClick=click return p end}
 e.mmdhl.SettingsTab=function() return ui end
 e.mmdhl.SettingsForm=function() ui.form=true return ui end
 e.include('mmdhl/life_ui.lua')
 for _,open in ipairs({e.mmdhl.BuildLifeSettings,e.mmdhl.BuildLifeSettingsForm}) do
  rows={} open()
  for _,key in ipairs({'ragdoll_state','stock_speech','stock_injury','passive_eyes'}) do
   local p=assert(rows['life.'..key])
   local c=e.GetConVar('mmdhl_life_'..key)
   for i,value in ipairs(p.choices) do
    host=true p:OnSelect(i,'',value) check(c:GetInt(),value,'host mode '..key)
    local other=value==0 and 1 or 0
    host=false p:OnSelect(other+1,'',other)
    check(c:GetInt(),value,'guest mode '..key)
   end
  end
  -- Quiet player reactions are a local choice, even on a server. Replay each mode after a fresh map.
  local players=assert(rows['life.player_reactions'])
  check(#players.choices,4,'quiet player reaction modes')
  check(life.Number('player_reactions'),1,'default is other players only')
  for i,mode in ipairs({0,1,2,3}) do
   check(players.choices[i],mode,'quiet player choice order')
   host=false players:OnSelect(i,'',mode)
   check(life.Number('player_reactions'),mode,'guest may edit listener setting')
   local _,loaded=map(false,saved,nil,nil,native)
   check(loaded.Number('player_reactions'),mode,'guest choice survives a new map')
  end
  players:OnSelect(2,'',1)
  host=false
  e.RunConsoleCommand('mmdhl_life_passive_after','0')
  rows['life.passive.import']:DoClick()
  check(life.Number('passive_after'),0,'guest import refused')
  host=true
  e.RunConsoleCommand('mmdhl_life_passive_cap','12')
  rows['life.passive.import']:DoClick()
  check(life.Number('passive_after'),1,'host imports the real threshold')
  check(life.Number('passive_cap'),10,'host imports per-hit damage cap')
  check(life.Number('mortal'),100,'threshold import never touches mortality')
  rows['life.profile']:OnSelect(3,'','wince')
  rows['life.profile.map']:DoClick()
  check(life.FaceProfile(actor),'wince','local profile for the targeted actor')
  check(applied,1,'profile reached native writer')
  check(edited,true,'open mapping editor')
  local moods={'hurt1','hurt2','hurt3','hurt4','fear','strain','tired','winded','laugh'}
  local menu=rows['life.preview.kind']
  check(#menu.choices,#moods,'nonverbal preview menu')
  for i,moment in ipairs(moods) do
   check(menu.choices[i],moment,'preview choice')
   menu:OnSelect(i,'',moment)
   rows['life.preview.listen']:DoClick()
   check(played[#played],moment,'preview the selected reaction')
  end
  check(rows['life.composure'].name,'mmdhl_life_composure','enemy composure row')
  check(life.Number('composure'),50,'host composure default')
 end
 local _,loaded=map(false,saved,nil,nil,native)
 loaded.here[actor]={asset=asset}
 check(loaded.FaceProfile(actor),'wince','saved profile restored after reload')
 loaded.here[actor].asset=('b'):rep(64)
 check(loaded.FaceProfile(actor),'default','profile isolated by asset')
end
function tests.savemigration()
 local old={sv_rpe_ragdoll_phys_reference_mass=114,sv_rpe_death_stiff_enable=0}
 local data={[hostFile]={mmdhl_life_dying=180},[eeerFile]={version=1,active=true,took={mmdhl_life_lasting=161}}}
 local env,life=map(true,data,old)
 local original=env.file.Write
 local warned,n=0,0
 local host={IsListenServerHost=function() return true end}
 local guest={IsListenServerHost=no}
 env.game.SinglePlayer=no
 env.IsValid=function(p) return p==host or p==guest end
 env.player.GetHumans=function() return {guest,host} end
 env.mmdhl.L=function(k) return k end
 env.mmdhl.ChatPrint=function(p,text)
  check(p,host,'server warning stays with host')
  check(text,'life.save.failed','localized server warning')
  warned=warned+1
 end
 env.file.Write=function(path,t)
  if path==hostFile then n=n+1 return false end
  return original(path,t)
 end
 env.hook.Run('InitPostEntity')
 check(n,1,'one staged settings write')
 check(warned,1,'one host warning')
 check(data[eeerFile].recovery,nil,'no completion marker for a failed transfer')
 check(data[eeerFile].took.mmdhl_life_lasting,161,'history left intact')
 check(life.Number('weight'),100,'failed transfer stays out of live state')
 check(life.Number('death_stiff'),1,'failure does not partially apply')
 check(life.Number('dying'),180,'old player value remains')
 local nextMap,restored=map(true,data,old)
 nextMap.hook.Run('InitPostEntity')
 check(data[eeerFile].recovery,true,'successful retry completes')
 check(restored.Number('weight'),200,'retry weight')
 check(restored.Number('death_stiff'),0,'retry stiffness')
 check(restored.Number('dying'),180,'retry preserves player duration')
 local reads=0
 local read=nextMap.file.Read
 nextMap.file.Read=function(p,...)
  if p==eeerFile then reads=reads+1 end
  return read(p,...)
 end
 for i=1,10 do set(nextMap,'weight',90) set(nextMap,'weight',100) end
 check(reads,0,'no completed migration reread while using a slider')
end
function tests.savechoices()
 local a,b=('a'):rep(64),('b'):rep(64)
 local voices={{id='first',gender='female'},{id='second',gender='female'}}
 local data={[choicesFile]={version=1,characters={[a]={voice='first',temper='shy'}}}}
 local env,life=map(true,data,nil,voices)
 local original=env.file.Write
 local deny,n,warnings=true,0,0
 local requester={}
 env.IsValid=function(v) return v==requester end
 env.mmdhl.L=function(key) return key end
 env.mmdhl.ChatPrint=function(who,text)
  check(who,requester,'admin receives own error') check(text,'life.save.failed','admin warning') warnings=warnings+1
 end
 env.file.Write=function(k,t)
  if k==choicesFile then n=n+1 if deny then return false end end
  return original(k,t)
 end
 life.ChoiceOf(b,'female')
 local ok,reason=life.Choose(a,'voice','none',requester)
 check(ok,false,'voice save refused') check(reason,'save_failed','voice failure reported')
 check(warnings,1,'warning delivered once')
 check(life.ChoiceOf(a,'female').voice,'first','failed voice edit retains current choice')
 check(data[choicesFile].characters[a].voice,'first','failed voice edit preserves disk')
 deny=false env.flush()
 assert(data[choicesFile].characters[b],'pending automatic batch survived failed user edit')
 check(n,2,'one attempt and one pending batch')
 check(life.Choose(a,'voice','first',requester),true,'confirm automatic voice')
 check(n,3,'first confirmed choice must be saved')
 for _=1,40 do assert(life.Choose(a,'voice','first',requester)) end
 check(n,3,'no duplicate writes')
 assert(life.Choose(a,'voice','none',requester))
 local _,loaded=map(true,data,nil,voices)
 check(loaded.ChoiceOf(a,'female').voice,'none','changed choice survives an immediate reload')
end
function tests.savelocal()
 local actor={}
 local a=('a'):rep(64)
 local native={LifeVersion=function() return 6 end,LifeProfile=none}
 local data={}
 local env,life=map(false,data,nil,nil,native)
 life.here[actor]={asset=a,ent=actor,instance=1,on=true}
 env.IsValid=function(e) return e==actor end
 local messages,writes=0,0
 env.mmdhl.L=function(k) return k end
 env.notification={AddLegacy=function(k) check(k,'life.save.failed','localized client warning') messages=messages+1 end}
 local original=env.file.Write
 local fail=false
 env.file.Write=function(k,t)
  writes=writes+1
  if fail then return false end
  return original(k,t)
 end
 local body=env.mmdhl.bodySound
 assert(body.SetSkin(a,'bare'))
 assert(life.FaceProfile(actor,'wince'))
 for i=1,40 do
  assert(body.SetSkin(a,'bare')) assert(life.FaceProfile(actor,'wince'))
 end
 check(writes,2,'only changed profiles and skins are saved')
 fail=true
 local ok,why=life.FaceProfile(actor,'shout')
 check(ok,false,'profile save refused') check(why,'save_failed','profile failure reason')
 check(life.FaceProfile(actor),'wince','last accepted profile kept')
 check(body.SetSkin(a,'clothed'),false,'skin save refused')
 check(body.Skin(a),'bare','last accepted skin kept')
 env.file.Delete=function() return false end
 check(body.SetSkin(a,nil),false,'delete failure reported')
 check(body.Skin(a),'bare','failed delete retains skin')
 check(messages,1,'no warning storm')
 fail=false
 assert(life.FaceProfile(actor,'shout')) assert(body.SetSkin(a,'clothed'))
 local nextMap,loaded=map(false,data,nil,nil,native)
 loaded.here[actor]={asset=a}
 check(loaded.FaceProfile(actor),'shout','profile saved after retry')
 check(nextMap.mmdhl.bodySound.Skin(a),'clothed','skin saved after retry')
 -- The stock file extension signals success once opened. Check a truncated write too.
 local previous='{"mmdhl_life_voice":65,"version":2}'
 local update='{"mmdhl_life_voice":75,"version":2}'
 data[clientFile]=previous
 env.util.TableToJSON=function() return update end
 env.file.Write=function(k,t) original(k,t==update and t:sub(1,8) or t) return true end
 check(life.SavePreference(clientFile,{}),false,'partial data refused')
 check(data[clientFile],previous,'previous content restored after a short write')
 env.util.TableToJSON=function() error('serialization failed') end
 check(life.SavePreference(clientFile,{}),false,'serializer failure contained')
 check(data[clientFile],previous,'previous content intact')
end

function tests.slider()
 for _,host in ipairs({true,false}) do
  local saved={}
  local e,life=map(host,saved)
  local key=host and 'reactions' or 'breath'
  local f=host and hostFile or clientFile
  local variable='mmdhl_life_'..key
  local write=e.file.Write
  local n=0
  e.file.Write=function(path,value) if path==f then n=n+1 end return write(path,value) end
  local function slide(v) e.RunConsoleCommand(variable,tostring(v)) end
  slide(80)
  check(saved[f][variable],80,'first slider edit saved immediately')
  for i=1,79 do slide(80-i) end
  check(n,1,'one immediate write during the drag')
  check(life.Number(key),1,'live slider responds immediately')
  e.flush()
  check(saved[f][variable],1,'last position saved')
  check(n,2,'one final write')
  check(e.timer.Exists('MMDHL.LifeSlider'),false,'no slider timer left')
  check(next(e.hook.GetTable().ShutDown or {}),nil,'no shutdown hook left')
  slide(150)
  e.hook.Run('ShutDown')
  check(saved[f][variable],150,'shutdown finishes pending save')
  slide(45)
  e.include('mmdhl/life.lua')
  check(life.Number(key),45,'hot reload finishes pending save')
  local mode='mmdhl_life_'..(host and 'passive_eyes' or 'player_reactions')
  e.RunConsoleCommand(mode,'0') e.RunConsoleCommand(mode,'2')
  check(saved[f][mode],2,'dropdown choices remain immediate')
  check(e.timer.Exists('MMDHL.LifeSlider'),false,'no polling after a mode change')
 end
end
assert(tests[case],case)()
print('PASS '..case)
