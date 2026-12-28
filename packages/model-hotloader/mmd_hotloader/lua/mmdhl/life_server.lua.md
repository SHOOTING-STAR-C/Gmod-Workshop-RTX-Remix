# life_server.lua

The server's half of life and feelings ([life.lua](life.lua.md)). It keeps a mind ([life_model.lua](life_model.lua.md)) for every
character somebody can see, finds the facts and tells the clients what follows. It never says how a face looks.

## Who, and when

It follows [carrier.lua](carrier.lua.md)'s hooks: `MMDHLCharacterAppeared`, `MMDHLCharacterChanged`, `MMDHLCharacterGone`. A mind moves
with its character: into the body that stands in for an NPC (the active ragdoll), back again, and into the corpse. One timer
(`MMDHL.Life`, 0.05 s, at most 10 minds and one millisecond a turn, `Life.SLICE`) serves whoever is due, the longest waiting first: ten
times a second while something is going on, four times at ease, every 2.5 s with nobody near. With nobody here there is no timer and no
hook of the game's.

What costs is asking the game, not the arithmetic: a line of sight first of all, then the bones. So where she looks from comes from the
body of her head (the `eyes` attachment is asked for once), and whether two characters see each other is one question for both, asked
again after 1.4 to 2.2 s.

## The facts

- **Hits** (`PostEntityTakeDamage`): all of a tick are one, so a shotgun is one blow, and what a stand-in body passes on to its NPC does
  not count twice. Falls and what hits a ragdoll come through `Life.Impact` (one collision callback a ragdoll, the sound lane's
  `life_sound.lua` where it is there).
- **Noises and near misses**: `PostEntityFireBullets`, loud sounds of the world, explosions (heard through whatever they hurt: a server
  gets no sound of them), things thrown past them.
- **Hands**: the physics and gravity gun, carrying, letting go gently or in the air; a hand or two frozen: she hangs.
- **Water, fire, height, speed, health, what an NPC fights.**
- **People**: who is near and in sight (asked again after 0.6 to 1 s), who looks into her eyes, a gun or the game's camera pointed at her,
  a flashlight in her face, somebody who walks into her, a wave or another gesture, the use key, chat; others like her: two who stand
  together look at each other now and then, the first time some five seconds after they came to stand together, and those who see one
  hurt, or a player, turn to them. A friend may be up to `Life.BESIDE` (105) degrees off her front, for side by side is how people put
  two: there it is a short glance out of the corner of her eyes, with the head at its limit. Who stands behind her is not looked for.
- **What she holds**: her fingers close round it (`Life.GripOf`).
- **Tools**: once a second, whether a tool, a saved pose or another add-on holds her face or eyes (an eye bone that is really turned
  or moved, not one that was written once), and whether she is frozen: a ragdoll somebody posed, froze all over or made a statue of is
  a picture, nothing in it moves by itself or feels a blow, and it is looked at once a second. One frozen part: she hangs from it; two to eleven:
  somebody is posing her, and only a blow moves her.
- **Held or hanging** (`Life.Carry`): in tries. At once the free hand goes to the one that is held, the legs draw up and look for the
  ground, her eyes go to the hand, down and to whoever holds her (`Life.LooksAbout`); then she hangs with her head up and breathes,
  and tries again after a while with less, five times at most. With nobody near nothing of it.

A hit of some strength sends a hand to the place about a second later: a ragdoll's through the muscles in its joints
([life_body.lua](life_body.lua.md)), a standing NPC's through the natives. At most three ragdolls at a time (`Life.NECKS`) move by
muscle with nothing but their own idea behind it, a head turned to somebody, a knee drawn up; the rest use their eyes. (A place is taken by whoever is
in the joints' hands and moves, and by one whose wish stands until her body sleeps, five seconds at most, `Life.SETTLES`.) One that
sits, her chest upright, both thighs bent by more than 40 degrees and something under her, keeps her back straight and her head up
while somebody is about and she is not drowsy; one that hangs on a rope or is welded on her feet is upright too, and sits nowhere. (The
seat is asked for because the pose holds the thighs: on a rope bent legs would keep themselves bent.) A muscle gives like a spring and a head has
weight, so sitting or upright she lifts it until it is where she wants it. A wish that stands moves nobody: she sleeps with
it (`B.stands`).

The stock voice hook makes one decision per sound. The server keeps speech by default and tries
to replace recognized pain. Each setting offers the original, a replacement when possible or silence
for recognized cues. The trigger matches the actor class and complete sound stem. Alerts, unknown lines
and unrecognized sentences pass through. A stock injury claims the next 0.32 seconds so a pending
damage event does not start a second cry. If the damage handler has already chosen a tier, the server
uses it. Existing game lines with a known length continue to move the lips through `Life.Words`.
If that cue is already waiting in this tick's ordinary event list, only the matching
voice payload moves to the reliable stock offer. The hit, phase, direction, hand and
air fields continue through the ordinary route. A failed send leaves the game sound.
See [the adapter](life_sound.lua.md) for capability checks and local fallback.

Strength (`vigour`) goes with every hit and comes back in a minute or so, as far as her health goes. One without health of her own, a
ragdoll, faints when she has none left; an NPC or a player does not faint on their feet.

## Kept

Each model's temper and voice live in **data/mmd_hotloader/life_characters.json** under its full asset ID.
Version 2 distinguishes **ownVoice** from **ownTemper**. Older records with only **own** keep both fields.
An explicit choice of silence wins with or without a voice bank. An exact manual EEER voice or silent override
can repair an older automatic assignment once. The **importedVoice** marker prevents repeated transfers.
The model's new voice reset requests automatic selection without reapplying the former override.
The earlier voice and body sound add-ons' files are read only. In the absence of a choice,
**Life.VoiceFor** considers the character's size, pitch and how many other models share each voice.

Automatic assignments batch for two seconds. Manual changes save immediately so a map transition after a selection
keeps it. An unreadable or newer file stays untouched and changes last for that session only. Entity-specific picks
in a copy or save take priority over the model. The **MMDHLLife** entity modifier retains its own checked seed,
temper, voice and resting state. The [settings tests](../../../../../tools/tests/test_hotloader_settings_recovery.py.md)
cover existing profiles, exact paths, typed resets and an immediate reload.

## For other files

All take an entity, answer `false` for one the layer does not have, and may be called at any time:

| Call | What |
|---|---|
| `Life.Happen(ent, kind, strength, {dir=, bone=, by=, pos=})` | something happened to her (kinds: `K.HAPPEN`) |
| `Life.Feel(ent, by, name, value, ...)` | what another system knows of her (pain, fear, strain, tired, effort, cold, calm, anger) until `Life.Feel(ent, by)` |
| `Life.Body(ent, by, kind, held)` | what moves her: `living`, `limp`, `driven`, `dance`, `posed`; whether she is held |
| `Life.Look(ent, by, target, interest, seconds)`, `Life.LooksAt(ent)` | whom she looks at |
| `Life.Say(ent, moment, strength[, own])` | a sound of her voice, if she may speak now; `own`: nobody asked for it, so it is rare (see below) |
| `Life.Line(ent, name)` | an explicit stock line request, subject to the same recognition, assignment and capability checks |
| `Life.Hands(ent, by, left, right)` | a grip for each hand; `false`: that hand is somebody else's |
| `Life.Mind(ent)` | her feelings, read only, valid until the next call |
| `Life.Muscles(ent)` | for the joints' driver: the wish of her muscles, or nil |
| `Life.Burden(ent)` | who or what bears on her ([life_burden.lua](life_burden.lua.md)); also without the layer |
| `Life.Kill(person)`, `Life.Still(ent)` | a ragdoll of the library dies; seconds since anything moved or touched a body (0 while she lives or her nerves twitch) |
| `Life.Drowning(ent)` | how it goes with somebody under water ([life_drown.lua](life_drown.lua.md)): stage, strength of this wave, the way to the surface or the shore, the water's height |
| `Life.Impact(ent, physics object, speed, other)`, `Life.Bang(pos, strength, by)`, `Life.Notice(thing, seconds)`, `Life.Watch(ent, by)` | a blow, a noise, something to look at, something thrown |

## Something bears on her

A plain ragdoll that is awake wants off herself whoever stands there and whatever lies there (`Life.Under`), in bouts with pauses between them: she
gathers herself and pushes, now with more of the left, now of the right (on her front the back does it). A player sways at the first push and is
thrown off at the second or third, to the other side than she rolls to (`mmdhl.active.Shove`, setting `mmdhl_active_ragdoll_push`); a thing goes as far
as her muscles move it, and what does not move after some tries she accepts (another body on a pile after two: bodies come to rest). The badly hurt and the tired only push, and give up. Bodies the Dynamic Active Ragdoll has do it themselves.

## In the water

`Life.Water` steps whoever is a plain ragdoll, awake and in water (setting `mmdhl_life_drown`): strokes, one arm after the other, wilder when she
fights for air, and one `Tick` hook (`MMDHL.LifeSwim`, there only while somebody swims) that pushes at chest, belly and head: up until her mouth
is out, and toward the nearest place where the ground comes up to the water, which is looked for every five seconds (`shoreFrom`: eight ways,
a slope is a shore, a wall is not; whoever is on her way keeps to it). This is the only force from outside in the whole layer; the water gives it. Nothing while she is held or pinned in two places.
`Life.Crash(at, mass, fast, thing, wet)`: something heavy comes down beside somebody, into the water (the game's `OnEntityWaterLevelChanged`) or on the floor
(the sound of a hard blow). By its momentum; one look at those near for each; the nearest four start, each with a pause of some seconds. The strength of
feelings at 0 is off. While somebody swims her eyes go to the shore she is after or to whoever stands there, and her face works (`f.swims`).

Where RTX Water knows of no water under her mouth (a pool's edge, a quay) that is dry land, unless the mouth itself is wet. Somebody posed by hand in
two places or more is a picture and neither swims nor drowns. Whoever swims is served whether anybody is near or not.

`Life.Float` gives a body in water the lift of `mmdhl_life_float`, the trunk more than arms and legs; without air in her lungs she lies lower.

Hook `MMDHLDrown(ent, stage, x)` when that changes: `hold`, `struggle`, `gulp`, `out`, `back`, `gone`, nil when it is over.
Hook `MMDHLLifeFeeling(ent, feeling, strength)`, at most once a second a character: pain, fear, startle, relief, joy, faint, wake, death.

## Turning round

The natives turn eyes, head and chest. When somebody she looks at stands more than `Life.ASIDE` (50) degrees off her way for a
moment, an NPC that stands about turns round to them (`Life.Face`): its ideal yaw goes there in half a second to two, and the
game's own motor adds the steps. Never in a fight, on the move, held, posed, dancing, with "Lively" at 0 or `ai_disabled` on. The
`Tick` hook `MMDHL.LifeTurn` is there only while somebody turns.

## Small sounds

The default host limit on voluntary idle sounds is three awake characters within 520 Source units.
`mmdhl_life_idle_crowd 0` removes that limit. The default pause shared by a listener is 18 to 35 seconds.
`mmdhl_life_idle_frequency` scales both this pause and the individual character's pause.
A direct greeting can still get a response in a crowd. `Life.Asks` identifies the intended recipient.
`mmdhl_life_reaction_frequency` controls spontaneous vocal responses during continuing distress.
Both rates rescale existing vocal cooldowns when edited. This includes the pause shared by a listener.

## What a client may ask

The page and the menu ask for one of `Life.ASKS` for one entity. The server answers at most four a second (eight at once) for each
player, only for the host, an admin or somebody the game's own `CanProperty` and prop protection let touch the character, and only
values it knows.

A new library ragdoll without a stored choice uses the spawn setting, which defaults to lifeless.

Picking up a passive character is separate from striking one. A held body ignores floor contact from the beam. Releasing a hold has a 120 ms allowance for low-speed contact. A real fall or a new shot still works, and the active engine can wake a lifeless spawn.

Press Use within 96 units to help a temporarily fainted ragdoll regain consciousness. A downed character who can still respond briefly looks back. A held or posed character is left alone. These interactions neither change the countdown after a fatal hit nor interfere with water rescue.

The active controller reports whether a hurt body is lying down. A temporary faint keeps the last look through
the beginning of the release, then lets the eyelids and jaw rest. A pickup suppresses pending automatic pulses
without suppressing an independent hit. A fully frozen body still reaches the end of the passive stage.
The server checks the head and torso before a character tries to turn onto a cheek. Manual pain shapes
count as a posed face. Bringing a character back clears prior muscle targets and defers the first sigh
until the new state has had a chance to reach the client.

## Damage and passive reactions

`mmdhl_life_passive_after` defaults to zero, leaving ordinary stage timing intact. A positive value
counts independent hits on an undriven ragdoll. Each contributes at most `mmdhl_life_passive_cap`,
even when several pellets arrive together. The total has no decay or body-part multiplier.
Fall and crushing damage, frozen or manually posed characters, the NPC's own fatal hit and water
rescue do not start this mode.

The threshold ends voluntary reactions without killing a living library ragdoll. It enters stage 3
with no automatic deadline. Impacts and displaced air remain possible. A later lethal hit still
starts the final clock. On a body already declining the threshold stops voluntary activity while
the ordinary remaining deadline and damage rules continue to apply. The passive choice persists
in a copied ragdoll. Bring to life clears both counters. Lifeless props remain distinct and have
no stage. Disabling headshots now prevents a small follow-up shot from bypassing the ordinary clock.

A physical response raises `MMDHLLifeBlow`. A purely passive response no longer reports a separate
pain emotion. One real fall can produce a short movement at the contact. A pickup releases
the old motor targets, and a frozen character discards queued movements. Pressure and sudden
contact take the full reaction slider before anatomical limits. The face and displaced air have
their own normalized ranges.

## Movement priorities and diagnostics

The host controls `moving_budget`, `passive_budget` and `nerve_budget` under the `mmdhl_life_`
prefix. Defaults are 6, 4 and 4. The server reuses cached sight and distance, marks fresh impacts,
and arbitrates before waking bodies. Only when slots are busy does it seek additional visibility
information. A sustained overrun of the existing mind update budget first defers unseen movements.
The optional `reflex` setting adds a slow forearm or calf contraction when a resting character
is awake and near a witness. Sometimes a weaker contraction follows on the other side.
A pickup or fresh hit interrupts the contraction. The setting shares ordinary scheduling
and creates no timer or controller. `organic` controls small changes of pose at rest and
during conscious decline. A change of stage transfers a movement slot before the next
physics update, even when several characters become passive in the same turn.

The optional trace reports the requested stage, threshold, movement, admission decision, available
slot, joint travel limit, actual motor onset and release timing. Fixed seeds affect freshly spawned
characters. Existing modifiers retain their saved seeds. See the [movement tests](../../../../../tools/tests/hotloader_motion_recovery.lua.md).

Life reconciles the set of served characters on live group changes, body handoffs and disappearances. It releases the simulation timer and damage callbacks when the last served character leaves. Capture and Resume use an immediate recheck and publish the actual base pose. Ordinary interactions still take the cheaper cleanup path. Social attention reads the host’s range, angle and hold controls. For hostile NPCs, the host can blend their combat expression with the full response independently of aggression.

The first threshold hit publishes its stage before dispatch. Its hand release travels with
the impact so a later release cannot erase the new reflex. Reviving that character issues
a silent state indication. No new network message type or client request is involved.

## Event capacity

The server keeps at most 48 pending events and sends at most 24 per visible
listener. Only a full list compares priorities. A change of state, a hand
release, a real contact and the mouth cue of a spoken line take precedence
over automatic gestures. Filtering happens before each listener's selection.
Surviving events keep their order. If capacity removes a queued voice for
every listener, its speaking and social cooldowns are cancelled. A line the
engine is already speaking retains its ordinary lock. The optional trace reports
which cue was refused or displaced at each cap.

Releasing an actor also forgets the values last sent for that binding, including the
gaze target and bone lookup. An actor returning without a stand-in publishes all of
its state again and picks up a model choice made while hidden. Changing the asset
while hidden creates a fresh mind. A genuine handoff still keeps the same character.

A host or admin's explicit voice or temper edit takes effect only after the file is saved. Selecting an already confirmed value again skips the write. An automatic batch already pending survives a failed manual choice.

A calm player’s short social cue can reach nearby listeners. Eligibility and cooldowns still
apply. Breathing and tired breaths remain separate.

A damaging event can alert five nearby witnesses. The two nearest eligible
actors get first consideration, then three places go to actors who have
waited longest. Ties use distance and entity index. Posed characters and
actors unable to react leave their places free. The previous visibility,
hearing and cooldown rules still apply. The trace counts reach, obstruction,
state, cooldown and capacity. A direct impact uses the shared movement
priority only if it needs a new slot.

When a reduction in the movement or passive limit displaces active
contacts, the controller ranks them using the current aim. A stable
limit causes no extra aim sampling.

An actor already bringing a hand up can finish the associated glance before
returning a neighbor's look. The server acknowledges that exchange only
when the actual entity target survives the turn. A following nod belongs
to that reply. A protected look, manual pose or removed partner is recorded
in a local gaze trace when tracing is enabled.
