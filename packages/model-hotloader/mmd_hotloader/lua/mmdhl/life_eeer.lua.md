# life_eeer.lua

Server-side integration for [Life and Feelings](life.lua.md) and Enhanced Entity Animation and Expression Response
(EEER, Workshop item 3667904171). The Hotloader autorun loads this module through `life.lua`.
The active character has a single owner. EEER keeps ordinary characters and the player's death camera and steering.

## Ownership

Newer EEER checks `Life.Owns(ent)` itself and advertises `RPE_ASKS_OWNER`. Older versions require local guards around
the registration, damage, eyes, movement and sound callbacks. The velocity clamp's `CreateEntityRagdoll` registration
checks both the source and the new body. The separate mapping and steering hook stays installed.

The [Dynamic Active Ragdoll adapter](active_eeer.lua.md) may also wrap EEER. During its installation or removal,
`E.BeforeActive()` lifts only exposed Life guards. Its returned callback reattaches them after Active finishes and
reuses unchanged wrappers. This keeps Life outermost regardless of load order. Removal restores the original
function when it is still ours to restore. A third-party wrapper stays installed, and any retired guard it retained
passes through.

Before claiming a previously managed character, Life asks EEER to release its support. A fresh ragdoll that never
had EEER support keeps its mass, lift and posed flexes. While Life is off, the old EEER flex setter is observed.
At handoff, the adapter only restores shapes EEER still controls. Player edits survive.

The separate EEER injury voice add-on checks `EEERInjuryVoiceShouldPlay` but older versions otherwise still mute
the original pain sound. Its named `EEER_InjuryVoice_MuteDefaultPain` callback from `sv_injury_voice.lua` defers
to Life for owned actors. This works independently of the main EEER version. Ordinary NPCs retain the original
decision. Disabling Life restores the callback.

## One-time transfers

`E.TakeOver()` reads current convars at map startup. Only settings differing from the source defaults are candidates.
A Life value wins, including a slider deliberately moved back to its default while EEER was absent.
`data/mmd_hotloader/life_eeer.json` version 2 records completed groups, the historical transfers in `took` and
any pending explicit defaults in `keep`. These entries are history. A later start never reapplies an old transfer
over a player's new value. Unreadable or newer records remain untouched. EEER's files are read only.

| Group | Transferred on the first eligible start |
|---|---|
| `active` | Active Ragdoll pain duration relative to 28 seconds. |
| `eeer` | Buoyancy and reference mass relative to 57 kg. |
| `after` | Random twitching, activity continuation and headshot response. |
| `recovery` | Wound protection, grip, subtle movement, muscle reflexes, brief stiffness, stumbling, passive facial response, final eye mode and limits, eye timing and impact jaw motion. |

New transfers keep EEER's passive-face opt-out on the face. Earlier transfers that changed the broader
`reactions` value remain as saved, even if it is zero.

The host can explicitly copy the cumulative damage threshold and per-hit cap from the [Life page](life_ui.lua.md).
Automatically importing a small threshold could end a long conscious stage early. Copying never changes mortality.
Saved model profiles remain with EEER. When enabled, the [client](life_client.lua.md) may read a matching model's
mouth assignments. Voice and skin choices use the separate [body sound adapter](life_sound.lua.md).

Run the [settings and compatibility regressions](../../../../../tools/tests/test_hotloader_settings_recovery.py.md)
and [Life scenarios](../../../../../tools/tests/test_hotloader_life.py.md). This module runs in-game and has no
command-line entry point or process exit code.

The adapter writes one combined settings record before applying transferred values or advancing the migration journal. If the settings write fails, the old values stay in place and the next startup retries. Returning a slider to its default does not reread completed groups.
