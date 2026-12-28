-- Load the production Life client and mind against two carriers of the same model
-- and a second model with an identically named .mdl file. No game API is required.
local folder,scenario=arg[1],arg[2]
local assets={('a'):rep(64),('b'):rep(64)}
local function path(i) return 'models/mmd/'..assets[i]..'/same.mdl' end
local profiles='mmd_hotloader/life_faces.json'
local eeer='rpe_transition/model_profiles.json'
local disk={[eeer]={profiles={other={assigned_models={'models/other/same.mdl'},mapping={mouth_a='wrong'}},
 assigned={assigned_models={path(1)},mapping={mouth_a='wide',mouth_e=''}}}}}
local function test(version,adapter)
 local now,reads,writes,reject=0,0,0,false
 local native,asked,chosen,slots,owners,sent,watch={},{},{},{},{},{}
 local events,trace={},{}
 local function yes() return true end
 local function noop() end
 local function entity(i,asset)
  local e={index=i,asset=assets[asset],path=path(asset),held=false,data={}}
  function e:EntIndex() return self.index end
  function e:GetModel() return self.path end
  function e:IsPlayer() return false end
  function e:IsRagdoll() return true end
  function e:GetNW2Int(k,d) return self.data[k] or d end
  function e:GetNW2Bool(k) return k=='MMDHLFaceHeld' and self.held end
  function e:LookupBone() return 1 end
  return e
 end
 local entities={entity(1,1),entity(2,2),entity(3,1)}
 local active={face=1,face_strength=80,face_pain=77,face_hit_style=4,face_fear=31,face_effort=53,
  face_strain=24,face_dying=48,hit_hold=2.7,pain_time=18,eyes=1,eye_speed=89,eye_moveback=.09,
  eye_horizontal=.62,eye_vertical=1.15,head_yaw=52,head_pitch=31,look_speed=110,body_follow=25,idle=1,face_eeer=1}
 local vars={hit_refresh=600,hit_extend=1500,grip=1,guard_wound=1,hands=1,passive_face=0,passive_eyes=3,
  passive_roll=40,passive_hold=1200,passive_up=33,passive_open=0,passive_settle=2500,passive_mouth_min=55,passive_mouth_max=93}
 local L={active=true,parts={},A='A',B='B',WHO='who',LOOK='look',NET='events',MOST_EVENTS=24,last={Rank=noop},Told=noop,
  Number=function(name) return vars[name] or 1 end,Trace=function(_,area,event,result) trace[#trace+1]={area,event,result} end,
  BonesOf=function() return {} end,PartOf=function() return 'chest' end}
 local m={life=L,native=native,L=function(k) return k end,active={Setting=function(name,d) return active[name] or d end},
  GetAsset=function(e) return e.asset end, IsCarrierModel=function(p) return p:match('^models/mmd/') end,
  Characters=function()
   local out={}
   for _,e in ipairs(entities) do out[e]={instance=e.index,kind='ragdoll',asset=e.asset} end
   return out
  end, GetMorphs=function()
   return {{name='short',original='あ'},{name='wide',original='wide'},{name='wrong',original='bad'}}
  end}
 local env=setmetatable({mmdhl=m,IsValid=function(x) return x~=nil and not (type(x)=='table' and x.removed) end,CurTime=function() return now end,
  RealTime=function() return now end,Entity=function(i) return entities[i] end,EyePos=noop,istable=function(x) return type(x)=='table' end,
  timer={Create=function(key,_,_,fn) if key=='MMDHL.LifeWatch' then watch=fn end end,
         Exists=function() return watch~=nil end,Remove=function() watch=nil end},
  cvars={AddChangeCallback=noop},hook={Add=noop,Remove=noop},
  file={CreateDir=noop,Read=function(k) reads=reads+1 return disk[k] end,
        Write=function(k,v) assert(k==profiles) if reject then return false end writes=writes+1 disk[k]=v end},
  util={TableToJSON=function(x) return x end,JSONToTable=function(x) return type(x)=='table' and x or nil end},
  net={Receive=function(_,cb) events.receive=cb end,ReadUInt=function() return 1 end},
  math=setmetatable({Clamp=function(v,lo,hi) return math.max(lo,math.min(hi,v)) end},{__index=math})},{__index=_G})
 native.LifeVersion=function() return version end
 native.SetLife,native.LifeMood,native.LifeTemper,native.LifeGaze,native.LifeHands=yes,yes,yes,yes,yes
 function native.LifeSettings(...)
  local n=select('#',...)
  assert(n>0 and n<=64 and n%2==0,'malformed LifeSettings call')
  for i=1,n,2 do local key,v=select(i,...) asked[key]=v end
  sent.calls=(sent.calls or 0)+1
  return true
 end
 function native.LifeBody(id,kind,mask) owners[id]={kind=kind,mask=mask} end
 function native.LifeEvent(id,ev) sent.last={id,ev} return true end
 function native.LifeReach(id,hand,bone) sent.reach=bone or false return true end
 if version>=6 then
  function native.LifeProfile(id,style,intensity,stage,graphics,mask) chosen[id]={style,intensity,stage,graphics,mask} end
  function native.LifeMouthMap(id,...)
   local map={}
   for i=1,select('#',...),2 do
    local key,v=select(i,...)
    if v==2 then return false,21 end
    map[key]=v
   end
   slots[id]=next(map) and map or nil return true
  end
 end
 local widgets={}
 local W={}
 for _,name in ipairs({'SetWrap','SetAutoStretchVertical','SetTextColor','SetSortItems','OpenMenu','SetFont','DockMargin',
  'SetPaintBackground','DockPadding','SetScreenLock','SetDeleteOnClose'}) do
  W[name]=function(self,...) return self end
 end
 function W:Add(label)
  local widget=setmetatable({kind=label,parent=self,choices={},visible=true},{__index=W})
  widgets[#widgets+1]=widget
  return widget
 end
 function W:SetTitle(title) self.title=title end
 function W:SetText(text) self.text=text end
 function W:SetTall(h) self.h=h end
 function W:SetWide(w) self.w=w end
 function W:GetWide() return self.w or 265 end
 function W:SetSize(w,h) self.w,self.h=w,h end
 function W:SetPos(x,y) self.x,self.y=x,y end
 function W:Dock(side) self.side=side end
 function W:SetEnabled(on) self.enabled=on end
 function W:SetTooltip(t) self.tip=t end
 function W:SetVisible(v) self.visible=v end
 function W:IsVisible() return self.visible end
 function W:MakePopup() self.front=(self.front or 0)+1 end
 function W:Think() self.ticks=(self.ticks or 0)+1 end
 function W:Remove()
  if self.removed then return end
  self.removed=true
  if self.OnRemove then self:OnRemove() end
 end
 function W:Close()
  self.closed=true self:SetVisible(false) self:Remove()
  if self.OnClose then self:OnClose() end
 end
 function W:SetValue(value) self.value=value end
 function W:AddChoice(label,data) self.choices[#self.choices+1]={label,data or nil} end
 function W:select(i)
  local choice=self.choices[i]
  return self:OnSelect(i,choice[1],choice[2])
 end
 local screenW,screenH=1280,720
 env.ScrW=function() return screenW end
 env.ScrH=function() return screenH end
 env.TOP,env.BOTTOM,env.LEFT,env.RIGHT,env.FILL=1,2,3,4,5
 env.Color=function() return 'color' end
 env.vgui={Create=function(kind) return W:Add(kind) end}
 env.notification={AddLegacy=function() sent.failed=true end}
 m.UI={
  metrics=function()
   local scale=math.max(1,math.min(2,screenH/1080))
   return function(x) return math.floor(x*scale+.5) end,{Body='body',Strong='strong',Small='small'}
  end,
  button=function(parent,text,fn,height,font,primary)
   local w=parent:Add('DButton') w:SetText(text) w:SetTall(height) w.DoClick=fn w.primary=primary return w
  end,
  ownScale=function(frame) frame.scaled=true end,
  styleChoices=function(box) box.menuStyled=true end
 }

 local function load(name) return setfenv(assert(loadfile(folder..'/'..name..'.lua')),env)() end
 local K=load('life_model')
 -- Reuse the real state-tag decoder and event eligibility. Isolate the
 -- shared module's initialization so it cannot replace the recorder's net
 -- receiver, installed mind, local settings or the editor's in-memory files.
 local wire={model=K}
 local shared=setmetatable({mmdhl={life=wire},SERVER=false,CLIENT=false,
  include=noop,CreateConVar=noop,LocalPlayer=noop,net={Receive=noop}},{__index=env})
 setfenv(assert(loadfile(folder..'/life.lua')),shared)()
 L.STATE_MARK,L.STATE_EVENTS,L.EventState=wire.STATE_MARK,wire.STATE_EVENTS,wire.EventState
 L.ForgetOwners=wire.ForgetOwners
 assert(L.STATE_EVENTS.hit and not L.STATE_EVENTS.bubbles)
 local tagged={ev='hit',v='hurt1',seed=32*K.STATE.going+7,dice=3}
 local raw=tagged.seed
 assert(not L.EventState(tagged,0) and tagged.seed==raw,'legacy seed misread as a stage')
 assert(L.EventState(tagged,L.STATE_MARK)=='going' and tagged.seed==103,'tagged contact lost its state or visual seed')
 local function state(i,kind,mode)
  local mind=K.New(i*17,1,0) mind.state=mode or 'awake'
  local d=entities[i].data
  d.A,d.B=K.Pack(mind,{awake=mode=='dead' and 0 or 1},kind,false,false)
  d.who=K.PackWho(i*17,1,0)
 end
 for i=1,3 do state(i,'limp') end
 if adapter then adapter(native) end
 load('life_client')
 L.parts[1].on()
 assert(watch,'client watcher did not start')
 local function tick(dt) now=now+dt watch() end
 local function event(ev)
  L.ReadEvent=function() return {index=1,ev=ev,bone=1,s=.8,seed=9} end
  events.receive()
 end
 assert(L.FaceControlsAvailable()==(version>=6),'incorrect local face capabilities')
 if scenario=='versions' then
  local function crossing(want)
   state(1,'out','going') tick(.1)
   assert(L.Stage(entities[1])==3,'transition lost on an older native')
   assert(owners[1].kind==want,'incorrect physical fallback '..tostring(owners[1].kind))
   assert(L.KnowsOut()==(want=='out'),'capability disagrees with body')
   state(1,'limp','awake') tick(.12)
  end
  crossing(version>=4 and 'out' or 'limp')
  -- The older bridge can publish its version function after client setup.
  native.LifeVersion=function() return 5 end
  crossing('out')
  native.LifeVersion=nil
  crossing('limp')
  L.parts[1].off() assert(not watch)
  return
 elseif scenario=='partial' then
  assert(L.FaceProfiles and L.FaceControlsAvailable(),'profile-only support lost')
  assert(not L.FaceEditor,'the menu must not offer an unavailable editor')
  assert(L.FaceProfile(entities[1],'grit') and chosen[1][1]==2,'profile style not retained')
  assert(not L.FaceMap(entities[1],'mouth_a','short'),'accepted a mouth map without a writer')
  L.parts[1].off() assert(not watch)
  return
 end
 if version<6 then
  assert(asked.feeling and not asked.face_hit_style and not asked.hit_extend,'old client received new-only setting names')
  assert(not chosen[1] and reads==0 and writes==0,'loaded incompatible profile')
  event('hit') assert(sent.last[2]=='hit')
  return
 end
 if scenario=='toggle' then
  assert(slots[1] and slots[1].mouth_a==1,'EEER default not installed')
  -- SetLife(false) is a quarter-second leave operation. An immediate toggle
  -- reuses the native instance, but Life.here and its Lua bookkeeping are fresh.
  L.parts[1].off()
  active.face_eeer=0
  L.parts[1].on()
  assert(not slots[1] or slots[1].mouth_a==nil,'EEER inherited map leaked across a rapid switch')
 elseif scenario=='bubbles' then
  local n,water=0,0
  env.Vector=function(x,y,z) return x+y+z end
  native.LifeMouth=function() return 1,2,3 end
  L.BUBBLES={'burst'}
  env.effects={Bubbles=function(lo,hi,count,speed,dir)
   assert(lo==4 and hi==11 and count==14 and speed==60 and dir==0)
   n=n+1
  end}
  event('bubbles')
  env.RTXWater={Bubbles=function(_,kind,s)
   assert(kind=='burst' and s==.8)
   water=water+1 return true
  end}
  event('bubbles')
  assert(water==1 and n==1,'missing fallback or duplicate bubbles')
  env.RTXWater.Bubbles=function() return false end
  event('bubbles')
  assert(n==2,'failed custom drawing must use the engine fallback')
 elseif scenario=='editor' then
  local a,b,c=unpack(entities)
  -- Record the real Life.Ask serializer. Merely opening a selector or moving
  -- the aim away must never send a preview or move the trial to another actor.
  local calls,writing={},nil
  L.ASK_AT,L.NET_ASK=wire.ASK_AT,wire.NET_ASK
  L.Aimed=function() return b end
  env.net.Start=function(name) assert(name==wire.NET_ASK and not writing) writing={} end
  env.net.WriteUInt=function(what,bits) assert(bits==4) writing.what=wire.ASKS[what] end
  env.net.WriteEntity=function(ent) writing.ent=ent end
  env.net.WriteString=function(value) assert(value=='') end
  env.net.SendToServer=function() calls[#calls+1]=writing writing=nil end
  m.library={Row=function(id) return {name=id==assets[1] and 'Selected' or 'Other'} end}
  local library=W:Add('DFrame') m.window=library
  local function open(target)
   local start=#widgets
   L.FaceEditor(target)
   local frame=L.FaceWindow
   assert(frame and frame.scaled and frame.title=='life.profile.map' and frame.front==1)
   local buttons,selectors,scroll={},{},nil
   for i=start+1,#widgets do
    local item=widgets[i]
    if item.kind=='DComboBox' then assert(item.menuStyled) selectors[#selectors+1]=item end
    if item.kind=='DButton' then buttons[item.text]=item end
    if item.kind=='DScrollPanel' then scroll=item end
   end
   assert(scroll and scroll.side==env.FILL and buttons['common.close'],'missing scroll or close control')
   assert(frame.x>=0 and frame.y>=0 and frame.x+frame.w<=screenW and frame.y+frame.h<=screenH)
   if screenW>=1024 then assert(frame.x>screenW*.60,'the editor still covers the screen centre') end
   local chooser=table.remove(selectors,1)
   assert(chooser and #chooser.choices==8 and #selectors==12)
   local row=buttons['life.try.hurt'].parent
   row:PerformLayout(frame.w-40,row.h)
   local right=0
   for _,verb in ipairs({'hurt','startle','calm'}) do
    local p=buttons['life.try.'..verb]
    assert(p.tip=='life.try.tooltip' and p.x>=right and p.w>0 and p.x+p.w<=frame.w-40)
    right=p.x+p.w
   end
   return frame,buttons,selectors,chooser
  end
  local frame,buttons,boxes,chooser=open(a)
  local reset=buttons['life.profile.clear']
  assert(#boxes==12 and reset and not library.visible and #calls==0 and writes==0)
  assert(chooser.value=='life.profile.default')
  chooser:select(5)
  assert(chooser.value=='life.profile.gasp' and chosen[1][1]==3 and chosen[2][1]==-1 and chosen[3][1]==3)
  assert(#calls==0,'profile change sent a trial')
  for i,verb in ipairs({'hurt','startle','calm'}) do
   buttons['life.try.'..verb]:DoClick()
   assert(#calls==i and calls[i].ent==a and calls[i].what==verb,'the selection or command changed')
  end
  local function think(f) tick(.21) f:Think() end
  a.held=true think(frame)
  assert(frame.ticks==1 and not buttons['life.try.hurt'].enabled,'held pose or base frame handling lost')
  buttons['life.try.hurt']:DoClick()
  a.held=false state(1,'dance') think(frame) buttons['life.try.calm']:DoClick()
  state(1,'posed') think(frame) buttons['life.try.startle']:DoClick()
  assert(#calls==3,'manual pose or dance was disturbed')
  state(1,'limp') think(frame)
  assert(buttons['life.try.hurt'].enabled)
  for i=1,3 do assert(#boxes[i].choices==3 and boxes[i].value=='life.profile.automatic') end
  for i=4,12 do assert(#boxes[i].choices==0) end
  assert(boxes[4].value=='EEER · wide' and boxes[7].value=='EEER · life.profile.off','accepted inherited choices visible')
  active.face_eeer=0 tick(.61) frame:Think()
  assert(boxes[4].value=='life.profile.automatic' and boxes[7].value=='life.profile.automatic','stale inherited choices')
  active.face_eeer=1 tick(.61) frame:Think()
  assert(boxes[4].value=='EEER · wide' and boxes[7].value=='EEER · life.profile.off')
  boxes[1]:select(3) boxes[3]:select(2)
  assert(chosen[1][5]==18 and chosen[2][5]==0 and chosen[3][5]==18)
  boxes[4]:OpenMenu()
  assert(#boxes[4].choices==5 and #boxes[5].choices==0)
  -- A rig can have a closing corrective that needs another opening shape.
  -- Hiding that dependency must not turn another automatically chosen slot off.
  native.LifeInfo=function(_,detail)
   assert(detail,'mapping needs detailed fit data')
   return {omitted=slots[1].mouth_a==-1 and {teeth='closing shape needs an opening vowel'} or {}}
  end
  boxes[4]:select(2)
  assert(boxes[9].value:find('life.profile.needs_vowel',1,true) and boxes[10].value=='life.profile.automatic',
   'editor concealed an unsupported clench or mislabeled another role')
  assert(slots[1].mouth_a==-1 and slots[3].mouth_a==-1 and boxes[4].value=='life.profile.off','disable only this slot')
  boxes[4]:select(3) assert(slots[1].mouth_a==0 and slots[3].mouth_a==0)
  assert(boxes[9].value=='life.profile.automatic','restored opening still reported missing')
  native.LifeInfo=nil
  boxes[4]:select(5) assert(slots[1].mouth_a==0 and sent.failed and boxes[4].value=='short')
  boxes[4]:select(1) assert(slots[1].mouth_a==1 and boxes[4].value=='EEER · wide')
  reset:DoClick() assert(chosen[1][5]==0 and chosen[3][5]==0)
  assert(library.visible and library.front==1 and not L.FaceWindow and frame.closed,'reset did not restore the library')
  local last=writes
  boxes[2]:select(3) buttons['life.try.hurt']:DoClick()
  assert(last==writes and #calls==3,'a closed popup still controlled its target')
  for _,dims in ipairs({{1920,1080},{3840,2160},{800,600},{320,480}}) do
   screenW,screenH=unpack(dims)
   local f,actions=open(a)
   assert(not library.visible and f.w>=math.min(screenW*.75,340))
   if screenH==2160 then assert(f.w>700 and f.h>1200,'4K UI did not scale') end
   actions['common.close']:DoClick() assert(library.visible and not L.FaceWindow)
  end
  local f=open(a) f:Remove()
  assert(library.visible and not L.FaceWindow,'external removal left an invisible library')
  library:SetVisible(false)
  f=open(a) f:Close() assert(not library.visible,'opening elsewhere revealed an already hidden library')
  library:SetVisible(true) screenW,screenH=1280,720
  local old=open(a) local nextFrame=open(c)
  old:OnRemove()
  assert(not library.visible and L.FaceWindow==nextFrame,'late removal exposed the previous window')
  screenW,screenH=1920,1080 think(nextFrame)
  f=L.FaceWindow
  assert(f and f~=nextFrame and f.x>screenW*.60 and not library.visible,'live resize lost placement or window ownership')
  c.data.MMDHLGeneration=2 think(f)
  assert(library.visible and not L.FaceWindow,'stale generation in editor')
  f=open(c) c.removed=true think(f) c.removed=nil
  assert(library.visible and not L.FaceWindow,'target removal left the library invisible')
  f=open(a) local replacement=W:Add('DFrame') replacement:SetVisible(false) m.window=replacement
  f:Remove() assert(not replacement.visible,'an unrelated replacement window was activated')
  m.window=library library:SetVisible(true)
  f,buttons,boxes,chooser=open(a)
  L.here[a]=nil
  think(f)
  boxes[2]:select(3) chooser:select(3) buttons['life.try.hurt']:DoClick()
  assert(last==writes and #calls==3 and library.visible and not L.FaceWindow,'stale editor wrote another model')

 elseif scenario=='controls' then
  for name,value in pairs(active) do
   if name~='face_eeer' then assert(asked[name=='idle' and 'attentive' or name]==value,'missing live setting '..name) end
  end
  for name,value in pairs(vars) do if name~='guard_wound' then assert(asked[name]==value,'missing response '..name) end end
  local before=sent.calls
  tick(.8) tick(.6) assert(sent.calls==before,'unchanged controls resent')
  active.face_hit_style=3 active.face_pain=0
  tick(.6)
  assert(asked.face_hit_style==3 and asked.face_pain==0 and sent.calls==before+1,'zero or changed style lost')
  vars.passive_face=1 active.pain_time=45 active.hit_hold=4 tick(.6)
  assert(asked.passive_face==1 and asked.pain_time==45 and asked.hit_hold==4)
  for style=0,4 do active.face_hit_style=style tick(.6) assert(asked.face_hit_style==style) end
  local r=L.here[entities[1]]
  event('reach') assert(sent.reach==1)
  event('hit') assert(r.cues,'missing hand cue')
  vars.grip=0 vars.guard_wound=0 tick(.6)
  assert(sent.reach==false and not r.cues,'disabled hold or hands linger')
  event('reach') assert(sent.reach==false)
  for _,ev in ipairs({'hit','faint','death','nerve','stiff'}) do event(ev) assert(not r.cues,'implicit hand cue '..ev) end
  assert(writes==0,'observing the client wrote a profile')
 elseif scenario=='profiles' then
  local a,b,c=unpack(entities)
  assert(slots[1] and slots[1].mouth_a==1 and slots[1].mouth_e==-1 and not slots[2] and slots[3].mouth_a==1,
   'EEER mapping must use the full carrier path')
  assert(L.FaceProfile(a,'shout') and chosen[1][1]==4 and chosen[3][1]==4 and chosen[2][1]==-1)
  assert(L.FaceProfile(c)=='shout' and L.FaceProfile(b)=='default')
  assert(L.FaceProfile(b,'subtle') and chosen[2][2]==70 and chosen[2][1]==-1)
  assert(not L.FaceProfile(c,'bad') and chosen[1][1]==4)
  assert(L.FaceMap(c,'mouth_a','short') and slots[1].mouth_a==0 and slots[3].mouth_a==0)
  assert(not L.FaceMap(a,'mouth_a','wrong') and slots[1].mouth_a==0)
  assert(not L.FaceMap(a,'outfit','wide'))
  assert(L.FaceMap(a,'graphics',true) and chosen[1][4] and chosen[3][4] and not chosen[2][4])
  assert(chosen[1][5]==42 and chosen[2][5]==0)
  assert(L.FaceMap(a,'blush','off') and L.FaceMap(a,'sweat','auto') and L.FaceMap(a,'tears','fitted'))
  assert(chosen[1][5]==18 and chosen[3][5]==18 and chosen[2][5]==0,'three independent overlay modes')
  assert(not L.FaceMap(a,'tears','invalid') and chosen[1][5]==18)
  active.face_eeer=0 tick(.6)
  assert(slots[1].mouth_a==0 and slots[1].mouth_e==nil,'inherited mapping survived opt-out or erased local override')
  assert(disk[profiles].characters[assets[1]].mapping.mouth_a=='short')
  assert(reads==2,'a steady profile repeatedly read from disk')
 elseif scenario=='reload' then
  assert(chosen[1][1]==4 and chosen[1][5]==18 and chosen[2][2]==70 and slots[3].mouth_a==0,'user choice lost after reload')
  assert(writes==0)
  assert(L.FaceMap(entities[3],'reset') and slots[1].mouth_a==1 and chosen[1][5]==0)
 elseif scenario=='inherited' then
  local a,c=entities[1],entities[3]
  L.FaceEditor(a)
  for _,widget in ipairs(widgets) do
   if widget.kind=='DComboBox' then
    assert(not (widget.value or ''):find('EEER',1,true),'editor presented a rejected mapping as active')
   end
  end
  assert(L.FaceMap(a,'mouth_a','short') and slots[1].mouth_a==0 and slots[3].mouth_a==0,
   'bad legacy slot blocked a valid user selection')
  reject=true
  assert(not L.FaceProfile(a,'wince') and L.FaceProfile(a)=='default','failed save changed the live profile')
  assert(not L.FaceMap(a,'mouth_a','wide') and slots[1].mouth_a==0 and slots[3].mouth_a==0,
   'a failed file write discarded the previous profile')
 elseif scenario=='ownership' then
  local e=entities[1]
  state(1,'driven','dying') tick(.1)
  assert(chosen[1] and chosen[1][3]==2 and owners[1].kind=='driven','the driven face did not receive its stage')
  for _,k in ipairs({'living','driven','limp','out','dead'}) do
   state(1,k,k=='dead' and 'dead' or k=='out' and 'going' or 'awake') tick(.1)
   e.held=true tick(.1) assert(bit.band(owners[1].mask,1+2+4+128)==0,'pose ownership lost '..k)
   event('hit') tick(.1) assert(bit.band(owners[1].mask,1+2+4+128)==0,'hit displaced manual pose')
   e.held=false tick(.1) assert(not owners[1].mask or bit.band(owners[1].mask,1+2+4+128)==135,'resume failed '..k)
  end
  assert(chosen[1][3]==4)
  state(1,'dance') tick(.1) assert(owners[1].mask==32,'dance claimed by Life')
  state(1,'posed') tick(.1) assert(owners[1].mask==0,'pose claimed by Life')
  assert(#trace>0)
 end
 L.parts[1].off() assert(not watch)
end
if scenario=='inherited' then disk[eeer].profiles.assigned.mapping.mouth_i='wrong' end
if scenario=='versions' then
 test(6,function(n) n.LifeVersion=function() return '6' end end)
 test(4,function(n) n.LifeVersion=function() return '4' end end)
 test(3)
 for _,probe in ipairs({false,'6',true,{},function() return nil end,function() end,
  function() return 'unknown' end,function() error('adapter missing') end,
  function() return 0/0 end,function() return math.huge end,function() return 4.5 end}) do
  test(0,function(n) n.LifeVersion=probe n.LifeProfile=function() error('incompatible profile') end end)
 end
 test(0,function(n) n.LifeVersion=nil end)
elseif scenario=='partial' then
 test(6,function(n) n.LifeMouthMap=nil end)
 test(6,function(n) n.LifeMouthMap=true end)
elseif scenario=='legacy' then test(5)
elseif scenario=='profiles' then test(6) scenario='reload' test(6) scenario='profiles'
else test(6) end
print('PASS '..scenario)
