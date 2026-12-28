-- The life layer beside the Workshop's Enhanced Entity Animation and Expression Response (EEER, item 3667904171): every
-- character the layer owns (Life.Owns) is left alone by it, everybody else stays its. An EEER that asks by itself says so with
-- the global RPE_ASKS_OWNER; for one that does not, this puts a question before the functions through which it touches an
-- entity. Server only, and nothing at all where EEER is not.
--
-- What concerns a player as a player stays EEER's: the death camera, the corpse of their own, steering it.
-- The first start beside EEER takes over, once, the few of its settings that have a like here and that somebody changed.
local Life=mmdhl.life
local E=Life.eeer or {} Life.eeer=E
-- A Lua refresh can arrive with either set of guards on the live functions.
if E.Unwrap then E.Unwrap() end
if E.StopListening then E.StopListening() end
local FILE='ragdoll_pain_expression_transition_sv.lua'
function E.Present() return isfunction(RPE_RegisterSpawnedRagdollSupport) and isfunction(RPE_ConfirmRagdollOrigin) end
function E.Asks() return (tonumber(RPE_ASKS_OWNER) or 0)>=1 end
local clearing=setmetatable({},{__mode='k'})
local function ours(ent) return not clearing[ent] and Life.Owns(ent) end
-- A function of EEER's own, not somebody's wrapper round it.
local function bare(f) local i=debug.getinfo(f,'S') local src=i and i.short_src or '' return src:find(FILE,1,true)~=nil or src:find('rpe/',1,true)~=nil end
-- id -> {wrapper=, table=, name=, original=} of what stands in EEER's place. The Dynamic Active Ragdoll has wrappers of its own
-- (active_eeer.lua) and renews them every two seconds. Keep Life outside Active for either load order.
local held={}
E.held=held
local function guard(t,name,id,answer,which)
 if not istable(t) or not isfunction(t[name]) then return end
 local f,h=t[name],held[id]
 if h and h.table==t and (h.wrapper==f or not bare(f)) then return end
 which=which or 1
 local function wrapper(a,b,...)
  -- A foreign wrapper can retain us after removal. Never apply two ownership checks through it.
  if not held[id] or held[id].wrapper~=wrapper then return f(a,b,...) end
  local ent=a if which==2 then ent=b end
  if ours(ent) or which==3 and ours(b) then return answer end
  if name=='RPE_SetExpressionFlex' and E.Note then E.Note(ent,b,...) end
  return f(a,b,...)
 end
 held[id]={wrapper=wrapper,table=t,name=name,original=f}
 t[name]=wrapper
end
local HOOKS={{'EntityTakeDamage','RPE_Transition_Damage'},{'EntityTakeDamage','RPE_Transition_RagdollDamage'},{'EntityTakeDamage','GSL_Ragdoll_DEATH_EXPRESS'},
 {'CreateEntityRagdoll','RPE_VelClamp_Register'}}
local function guardHook(event,name)
 local list=hook.GetTable()[event] local f=list and list[name]
 if not isfunction(f) then return end
 local id=event..'/'..name local h=held[id]
 if h and (h.wrapper==f or not bare(f)) then return end
 local function wrapper(ent,...)
  if not held[id] or held[id].wrapper~=wrapper then return f(ent,...) end
  if event=='CreateEntityRagdoll' then
   -- Older EEER registers its own velocity clamp directly, even on a passive body. Leave the
   -- separate steering and source-to-corpse hook installed for every player.
   if ours(ent) or ours((...)) then return end
  elseif ours(ent) then
   -- (EEER makes sure here that a player leaves a ragdoll it can steer.)
   local own=RPE_PLAYER_RAGDOLL
   if ent:IsPlayer() and istable(own) and isfunction(own.enabled) and isfunction(own.configure) and own.enabled() then own.configure(ent) end
   return
  end
  return f(ent,...)
 end
 held[id]={wrapper=wrapper,event=event,name=name,original=f}
 hook.Add(event,name,wrapper)
end
-- The optional injury add-on has two independent decisions. A veto of its voice alone
-- still lets its old hook mute the game's sound. Defer both decisions for a Life actor.
-- It can be installed without the main EEER add-on or alongside an owner-aware version.
local injury
local PAIN_HOOK='EEER_InjuryVoice_MuteDefaultPain'
local function injuryGuard(on)
 local list=hook.GetTable().EntityEmitSound
 local f=list and list[PAIN_HOOK]
 if injury and f==injury.wrapper then
  if not on then hook.Add('EntityEmitSound',PAIN_HOOK,injury.original) injury=nil end
  return
 end
 if not on then injury=nil return end
 if not isfunction(f) then return end
 local source=debug.getinfo(f,'S')
 if not source or not (source.short_src or ''):find('sv_injury_voice.lua',1,true) then return end
 local function wrapper(data,...)
  if injury and injury.wrapper==wrapper and data and Life.Owns(data.Entity) then return end
  return f(data,...)
 end
 injury={original=f,wrapper=wrapper}
 hook.Add('EntityEmitSound',PAIN_HOOK,wrapper)
end
function E.Wrap()
 if not E.Present() or E.Asks() then
  if next(held) then E.Unwrap() end
  injuryGuard(true)
  return false
 end
 injuryGuard(true)
 for _,name in ipairs({'RPE_CanManageRagdollPersistentSupport','RPE_CanAffectRagdollWithoutBudget','RPE_ProcessBudgetAllowsEntity','RPE_QueueSpawnedRagdollSupport','RPE_RegisterSpawnedRagdollSupport',
  'RPE_ApplyRagdollPhysTable','RPE_ApplyRagdollBuoyancy','RPE_StartDeathStiffController','RPE_RegisterRagdollCollisionFilter','RPE_RegisterGripRagdoll','RPE_SetExpressionFlex','register_eye_track_entity','apply_eye_tracking'}) do guard(_G,name,name,false) end
 for _,name in ipairs({'can_affect','register_entity','on_damage','update'}) do guard(RPE_LIVING_BODY,name,'body.'..name,false) end
 for _,name in ipairs({'acquire','allow_write'}) do guard(RPE_LIVING_FACE,name,'face.'..name,false) end
 guard(RPE_RANDOM_TWITCH,'apply_pulse','twitch.pulse',false) guard(RPE_RANDOM_TWITCH,'register','twitch.register',false)
 guard(RPE_MUSCLE_REFLEX,'apply','reflex.apply',false) guard(RPE_MUSCLE_REFLEX,'register','reflex.register',false)
 guard(RPE_WOUND_GRAB,'trigger','grab.trigger',nil) guard(RPE_WOUND_GRAB,'schedule_constraint_clear','grab.clear',nil)
 guard(RPE_SOUND,'register_impact_ragdoll','sound.impact',false) guard(RPE_SOUND,'play_death','sound.death',nil,3)
 guard(RPE_HEADSHOT,'on_living_damage','head.living',false)
 -- (These two name who died first and the corpse second.)
 guard(RPE_ACTIVITY_CONTINUATION,'consider','activity.consider',false,3) guard(RPE_DEATH_MOTION,'consider','motion.consider',false,3)
 for _,h in ipairs(HOOKS) do guardHook(h[1],h[2]) end
 return true
end
local function target(h)
 local t=h.table or hook.GetTable()[h.event]
 return t and t[h.name]
end
local function put(h,f)
 if h.event then hook.Add(h.event,h.name,f) else h.table[h.name]=f end
end
function E.Unwrap()
 injuryGuard(false)
 for id,h in pairs(held) do
  if target(h)==h.wrapper then put(h,h.original) end
  held[id]=nil
 end
end
-- What EEER had on an entity before it was ours goes, once.
local function clear(ent)
 clearing[ent]=true
 local ok,err=pcall(function()
  if ent:IsRagdoll() then
   if isfunction(RPE_RestoreRagdollPhysTable) then RPE_RestoreRagdollPhysTable(ent) end
   if isfunction(RPE_ClearRagdollRuntimeSupport) then RPE_ClearRagdollRuntimeSupport(ent) end
  else
   local living=RPE_LIVING_BODY local i=ent:EntIndex()
   local st=istable(living) and istable(living.states) and living.states[i]
   if st and st.ent==ent then if st.wasActive and isfunction(living.reset) then living.reset(ent,st) end living.states[i]=nil end
   local face=RPE_LIVING_FACE
   if istable(face) and istable(face.leases) and face.leases[ent] and isfunction(face.release) then face.release(ent,'model hotloader') end
  end
  local eyes=istable(EYE_TRACK_STATES) and EYE_TRACK_STATES[ent]
  if eyes and isfunction(reset_eye_track) then reset_eye_track(ent,nil,eyes) EYE_TRACK_STATES[ent]=nil end
 end)
 clearing[ent]=nil
 if not ok then ErrorNoHalt('[Model Hotloader life] EEER: '..tostring(err)..'\n') end
end
-- Whether EEER has, or had, a ragdoll. (One it never served is not touched by our clearing either: EEER's own clean-up writes
-- its lift and a shape or two.)
local function touched(ent)
 if not ent:IsRagdoll() then return true end
 return ent.RPE_SpawnSupportRegistered==true or ent.RPE_PhysTableApplied~=nil or ent.RPE_CollisionManaged~=nil or istable(EYE_TRACK_STATES) and EYE_TRACK_STATES[ent]~=nil
end
-- The switch turned off and on again beside EEER: an expression EEER still holds on a ragdoll goes, and what was there before it
-- comes back. What somebody posed meanwhile, with whatever tool, is theirs and stays: so only what EEER's own setter wrote, and
-- nobody after it, is put back. (Fingers and eyes EEER lets go of itself.)
local before,wrote=setmetatable({},{__mode='k'}),setmetatable({},{__mode='k'})
-- What EEER's setter writes on one of ours that it may have at the moment: with the layer off (listen), or with the switch of her kind
-- off (the guard's own wrapper, which stays then).
function E.Note(ent,shape,value)
 if not (IsValid(ent) and isnumber(shape) and ent:IsRagdoll() and mmdhl.IsMMD(ent)) then return end
 local w=wrote[ent] if not w then w={} wrote[ent]=w end
 w[shape]=tonumber(value)
end
local listening
local function listen(on)
 if listening then if RPE_SetExpressionFlex==listening.wrapper then RPE_SetExpressionFlex=listening.original end listening=nil end
 if not on or not isfunction(RPE_SetExpressionFlex) then return end
 local f=RPE_SetExpressionFlex
 local function wrapper(ent,shape,value,...)
  if listening and listening.wrapper==wrapper then E.Note(ent,shape,value) end
  return f(ent,shape,value,...)
 end
 listening={wrapper=wrapper,original=f}
 RPE_SetExpressionFlex=wrapper
end
function E.StopListening() listen(false) end
-- EEER -> Active -> Life. Only lift our own currently exposed callbacks during Active's installation
-- or removal. A third-party wrapper stays in place. Reuse unchanged callbacks on the periodic refresh.
local function afterActive()
 local changed=false
 for id,h in pairs(held) do
  if h.lifted then
   h.lifted=nil
   if target(h)==h.original then put(h,h.wrapper)
   else held[id]=nil changed=true end
  end
 end
 if changed and Life.active then E.Wrap() end
 if listening and listening.lifted then
  listening.lifted=nil
  if RPE_SetExpressionFlex==listening.original then RPE_SetExpressionFlex=listening.wrapper
  else listen(true) end
 end
end
function E.BeforeActive()
 if not listening and not next(held) then return end
 local any=false
 for _,h in pairs(held) do
  if target(h)==h.wrapper then put(h,h.original) h.lifted=true any=true end
 end
 if listening and RPE_SetExpressionFlex==listening.wrapper then
  RPE_SetExpressionFlex=listening.original listening.lifted=true any=true
 end
 if any then return afterActive end
end
local function remember(ent)
 if not ent:IsRagdoll() then return end
 local kept={} for i=0,ent:GetFlexNum()-1 do local v=ent:GetFlexWeight(i) if v~=0 then kept[i]=v end end
 before[ent],wrote[ent]=kept,nil
end
-- Whose each shape is, before EEER clears; then what is to be there. {shape = weight}
local function faceOf(ent)
 local w,kept=wrote[ent],before[ent] wrote[ent],before[ent]=nil,nil
 if not w then return nil end
 local want={}
 for shape,value in pairs(w) do local now=ent:GetFlexWeight(shape) if value and math.abs(now-value)<.02 then want[shape]=kept and kept[shape] or 0 else want[shape]=now end end
 return want
end
local function back(ent)
 if not IsValid(ent) then return end
 if ent:IsRagdoll() then if isfunction(RPE_QueueSpawnedRagdollSupport) then RPE_QueueSpawnedRagdollSupport(ent,false) end return end
 if not (ent:IsNPC() or ent:IsPlayer()) then return end
 if isfunction(register_eye_track_entity) then register_eye_track_entity(ent) end
 if istable(RPE_LIVING_BODY) and isfunction(RPE_LIVING_BODY.register_entity) then RPE_LIVING_BODY.register_entity(ent) end
end
local function owned(ent,mine)
 if not E.Present() or E.Asks() or not IsValid(ent) then return end
 if mine then
  E.Wrap()
  local want=ent:IsRagdoll() and faceOf(ent) or nil
  if touched(ent) then clear(ent) end
  if want then for shape,value in pairs(want) do if math.abs(ent:GetFlexWeight(shape)-value)>1e-3 then ent:SetFlexWeight(shape,value) end end end
 else if Life.switching then remember(ent) end timer.Simple(0,function() back(ent) end) end
end

-- Settings somebody changed there: EEER's variable, its default, ours, and how the one becomes the other. -------------------------
E.TAKEN='mmd_hotloader/life_eeer.json'
E.LIKE={
 -- How well a ragdoll floats: its share of what the engine gives (EEER's own default lifts by 1.3).
 {'sv_rpe_ragdoll_phys_buoyancy',1.3,'mmdhl_life_float',function(v) return v*100 end},
 -- What a body weighs, against the 57 kg of its table.
 {'sv_rpe_ragdoll_phys_reference_mass',57,'mmdhl_life_weight',function(v) return v/57*100 end},
}
-- What comes after a deadly hit (since 24 December 2026; ADR 0564): whoever had switched one of these off there finds it off here.
E.LIKE_AFTER={
 {'sv_rpe_random_twitch_enable',1,'mmdhl_life_twitch',function(v) return v*100 end},
 {'sv_rpe_activity_continue_enable',1,'mmdhl_life_run_on',function(v) return v end},
 {'sv_rpe_headshot_enable',1,'mmdhl_life_headshot',function(v) return v end},
}
-- (The active ragdoll's own pair: how long pain is shown.)
E.LIKE_ACTIVE={{'mmdhl_active_ragdoll_pain_time',28,'mmdhl_life_lasting',function(v) return v/28*100 end}}
local function percent(v) return v*100 end
local function seconds(v) return v*1000 end
-- Only shared meanings transfer. The total-damage cutoff could bypass a deliberately long stage.
-- Its import lives on the host's settings page and never changes mortality.
E.LIKE_RECOVERY={
 {'sv_rpe_grip_enable',1,'mmdhl_life_grip'},
 {'sv_rpe_twitch_enable',1,'mmdhl_life_organic'},
 {'sv_rpe_wound_grab_enable',1,'mmdhl_life_guard_wound'},
 {'sv_rpe_death_stiff_enable',1,'mmdhl_life_death_stiff'},
 {'sv_rpe_death_motion_enable',0,'mmdhl_life_death_motion'},
 {'sv_rpe_muscle_reflex_enabled',0,'mmdhl_life_reflex'},
 {'sv_rpe_ragdoll_passive_eye_transition_time',1.25,'mmdhl_life_passive_settle',seconds},
 {'sv_rpe_ragdoll_passive_hit_eye_strength',.65,'mmdhl_life_passive_roll',percent},
 {'sv_rpe_ragdoll_passive_hit_eye_hold',.9,'mmdhl_life_passive_hold',seconds},
 {'sv_rpe_ragdoll_passive_hit_mouth_min',.5,'mmdhl_life_passive_mouth_min',percent},
 {'sv_rpe_ragdoll_passive_hit_mouth_max',.95,'mmdhl_life_passive_mouth_max',percent},
}
local groups={eeer=E.LIKE,after=E.LIKE_AFTER,active=E.LIKE_ACTIVE,recovery=E.LIKE_RECOVERY}
local groupOf={mmdhl_life_passive_face='recovery',mmdhl_life_passive_eyes='recovery',mmdhl_life_passive_open='recovery',mmdhl_life_passive_up='recovery'}
for group,list in pairs(groups) do for _,l in ipairs(list) do groupOf[l[3]]=group end end
local function record()
 local raw=file.Read(E.TAKEN,'DATA')
 if not raw or raw=='' then return {} end
 local done=util.JSONToTable(raw)
 if istable(done) and (tonumber(done.version) or 0)<=2 then return done end
 -- Never overwrite an unreadable or newer record.
 MsgN('[Model Hotloader] Kept '..E.TAKEN..' unchanged. Unreadable or newer EEER settings.')
end
local completed={}
local function save(done)
 done.version=2
 if not Life.SavePreference(E.TAKEN,done) then return false end
 completed=done
 return true
end
-- A slider moved back to its default before EEER first loads is still an explicit choice.
-- Store only that fact until this group is imported. There is no permanent override of future defaults.
function E.KeepDefault(name)
 local group=groupOf[name]
 if not group or completed[group] then return end
 local done=record()
 if not done or done[group] then return end
 if not istable(done.keep) then done.keep={} end
 if not done.keep[name] then done.keep[name]=true save(done) end
end
local function previous(key,default)
 local c=GetConVar('sv_rpe_ragdoll_passive_'..key)
 return c and tonumber(c:GetString()) or default
end
local function eyes(set)
 local mode=GetConVar('sv_rpe_ragdoll_passive_eye_mode')
 local style=mode and mode:GetString():lower()
 local iris=previous('iris_enable',1)~=0
 local up=previous('eye_up_amount',.65)
 local maxUp=previous('iris_max_up',.35)
 local changed=not iris or math.abs(up-.65)>.001 or math.abs(maxUp-.35)>.001
 -- EEER's passive-hit switch controls the face. Keep existing Life movement and sound choices intact.
 local enabled=previous('enable',1)~=0
 if not enabled or previous('hit_enable',1)==0 then set('mmdhl_life_passive_face',0) end
 if not enabled or previous('eye_enable',1)==0 then
  set('mmdhl_life_passive_eyes',0)
 elseif style and (style~='up' or changed) then
  local pick=({up=2,freeze=3,rest=4,random=5})[style]
  if pick then set('mmdhl_life_passive_eyes',pick) end
 end
 if changed then set('mmdhl_life_passive_up',100*(iris and math.min(up,maxUp) or up)) end
 local gap=previous('iris_min_open',.3)
 if iris and math.abs(gap-.3)>.001 then set('mmdhl_life_passive_open',100*gap) end
end
function E.TakeOver()
 local done=record() if not done then return end
 local there=E.Present()
 if done.active and (done.eeer and done.after and done.recovery or not there) then completed=done return end
 local took=istable(done.took) and done.took or {}
 local keep=istable(done.keep) and done.keep or {}
 local plan={}
 local function set(name,value)
  local mine=GetConVar(name)
  if not mine or Life.Explicit[name] or keep[name] or tonumber(mine:GetString())~=tonumber(Life.DEFAULTS[name]) then return end
  local to=math.Clamp(math.Round(value),mine:GetMin() or 0,mine:GetMax() or 300)
  if to~=tonumber(mine:GetString()) then plan[name]=to end
  took[name]=to
 end
 for group,list in pairs(groups) do
  if not done[group] and (group=='active' or there) then
   for _,l in ipairs(list) do
    local theirs=GetConVar(l[1])
    local v=theirs and tonumber(theirs:GetString())
    if v and math.abs(v-l[2])>1e-3 then set(l[3],l[4] and l[4](v) or v) end
   end
   if group=='recovery' then eyes(set) end
   done[group]=true
  end
 end
 -- Failed transfers are eligible again on the next start. Existing choices and clocks stay intact.
 if not Life.SaveTransfer(plan) then return nil,'save_failed' end
 for name,to in pairs(plan) do
  GetConVar(name):SetString(tostring(to))
  if Life.Trace then Life.Trace(nil,'settings','migrate','adopted','setting',name,'value',to) end
 end
 for name in pairs(keep) do if done[groupOf[name]] then keep[name]=nil end end
 done.keep=next(keep) and keep or nil
 done.took=took
 if not save(done) then return nil,'save_failed' end
 return took
end

hook.Add('EEERInjuryVoiceShouldPlay','MMDHL.Life',function(ent) if Life.Owns(ent) then return false end end)
local function start() E.TakeOver() if Life.active then E.Wrap() elseif E.Present() and not E.Asks() then listen(true) end end
hook.Add('InitPostEntity','MMDHL.LifeEEER',start)
hook.Add('OnReloaded','MMDHL.LifeEEER',function()
 if Life.active then E.Wrap() else listen(E.Present() and not E.Asks()) end
end)
Life.parts[#Life.parts+1]={
 on=function()
  listen(false)
  hook.Add('MMDHLLifeOwns','MMDHL.LifeEEER',owned) E.Wrap()
  -- (Who is here already was told of before this could listen.)
  if Life.switching then for ent in pairs(Life.cast or {}) do owned(ent,true) end end
 end,
 off=function() hook.Remove('MMDHLLifeOwns','MMDHL.LifeEEER') E.Unwrap() if E.Present() and not E.Asks() then listen(true) end end}
