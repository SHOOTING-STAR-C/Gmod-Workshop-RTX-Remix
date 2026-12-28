# SM3 field review at 4K

28 December 2026 UTC · `codex/sm3-field-28` in `out/worktrees/rt28`.
The owner requested direct field testing, with RTX as the primary renderer
and no merge or Workshop publication.

## Installation

The field game began on the newer Workshop build `94f79c92`. This private
branch retains the SM3 work across the earlier revert and merges the current
Life code at `d26dd5564`. The four Model Hotloader binaries and both policy
records were rebuilt from the combined sources. The field loader stays at
1.1.1. Only the local test package selection changed. Other package decisions
and the 47 enhancement archives stayed in place.

Generation 244 selects `0.0.0-dev.20261228092502+67fdb797`.
SHA-256 `67805fa206f625748f91bde2ee0bd021a32f63396d642d690ef036890c36078e`.
Keep `out/sm3/field-28/candidate/package` in the primary checkout, and the
`trial-c/dev` rollback folder. The original settings and reports are in
`owner`. Each deployment has its own backups. The next dry run had no actions
and `nlctl status --verify` found zero drift in 4,284 files. Defender cleared
the package and its 2,702 extracted files.

## What changed

[ADR 0622](../decisions/0622-source-switch-recovery.md) covers the
[remaster handoff](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua),
the solid VGUI brushes, the initial background refresh and DLSS-G history
in the runtime fork at `eedc37893`. The earlier [main menu fix](main-menu-sm3-report.md)
remains. The [research notes](../RESEARCH.md#the-4k-renderer-switch-28-december-2026-utc)
give the failure cases and measurements.

## Final build in the field game

Each completed run used the 3840 × 2160 game window on a hidden desktop,
882 mounted Workshop add-ons out of 885 and the owner's settings. See
`runs/<name>/checked.json`, `console.log`, `remix-dxvk.log` and the original
PNGs. The suite captured the main menu, console and spawn menu. It changed
the renderer through the checkbox and through console commands.

| Run | Complete round trips | Observed result |
| --- | ---: | --- |
| `flat02` | 2 | 17 tagged slots restored twice. The settings timer resumed, then expired. All ten console samples passed. |
| `mirror02` | 1 | 234 slots restored. Native mirror in Source, remaster mirror and water on return. Console shown over the game without Q. |
| `agency03` | 1 | City behind the windows and helipad, crowbar and flashlight on return. All 28 moving-camera samples kept the test letters in place. |

Four visits logged `world draw with VS 3.0 and PS 3.0`. DLSS used 1920 × 1080
input with DLSS-G active. All 33 sampled settings matched their original
values on return. All three runs ended normally, with no Lua errors and
settings restored. The 27 spawn-menu and 22 console images passed
[the pixel checks](../../tools/qa/renderer_menu_pixels.py.md). The final
material rebuilds took about 5–18 seconds. The console checks measure the
visible text and background. Window captures sample presentation and cannot
certify every generated frame.

The earlier `construct03` run also checked the context menu, switched twice
and disconnected in Source. Its return to the main menu restored RTX. Eight
launches with the frame-generation change reached a playable scene without
another device loss. Three of the eight were recorded as quiet. The earlier
`construct02` GPU failure was on a quiet machine. The underlying cause
remains open. Keep that failure separate from the XuanFang investigation.

## Harness limitations and next step

The first reference attempt stopped because its Python executable lacked
Pillow. The successful reference restart used the installed Python 3.12.
Its one Lua error came from a blocked `showconsole` request. Subsequent
runs used the driver's console. The first Flatgrass diagnostic stopped at
a missing timer return value. `agency02` stopped after GMod joined a log
message to the acknowledgement. [The driver](../../tools/poc_session.py.md)
now accepts that form. Neither partial run counted as a completed cycle.

The targeted tests covered the controller, presenter, session driver,
compatibility and render guard. The two native presentation tests passed
and the runtime build reported 733 shader declarations with zero mismatches.
The full distribution matrix has not run on this private branch. Leave the
field build local. If a new launch fails, preserve its startup and driver
evidence before repeating it. Ask the owner before any release.

## XuanFang follow-up

The separate map investigation reported the same launch failure on XuanFang
using the Workshop package and the private SM3 package. Its isolated 4K run
completed with the initial model reload retained and the delayed one excluded
on that single-player map. That workaround is outside this branch and the
field package. The map team owns its validation. Check the queue setting
after load as well as the first playable view. No XuanFang run is included
in the three-map results above.

The [reload comparison](../RESEARCH.md#model-reloads-before-the-first-switch-28-december-2026-utc)
records the package and field-log checks. The earlier Construct GPU loss
preceded the second model reload. Keep the two incidents separate.
