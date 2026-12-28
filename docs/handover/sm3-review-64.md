# Renderer profiles and live effects

28 December 2026 UTC. Branch `codex/sm3-field-28`, [PR #64](https://github.com/SheepyLord/Gmod-Workshop-RTX-Remix/pull/64).
Extends the [previous field review](sm3-field-28-report.md) and incorporates
the gameplay and depth-of-field changes from `9735c8ef3`.

## What to review

1. Choose the next map renderer in the main menu. Close the renderer and
   diagnostics panels independently. Reload the page, disconnect and relaunch.
   Both panels return on a new launch, with RTX selected.
2. Under **Q > RTX Remix > Remix settings > Common Remix settings**,
   change the Source upscaler, quality or frame generator. Source defaults to
   full-resolution DLAA or FSR Native AA and follows the active RTX generator.
   The RTX overrides and the Source reset act independently.
3. Check decals, glass and water on both sides of a switch. Imported models
   use a separate pixel shader only on masked draws. Clearing the damage
   returns an eligible model to hardware skinning on the next pose.

[Profile and AA rules](../decisions/0629-map-renderer-and-profiles.md),
[map effects](../decisions/0630-keep-live-map-effects.md) and
[character masks](../decisions/0631-source-impact-masks.md).

## Installation

The field loader remains at 1.1.1. Generation 245 selects local build
`0.0.0-dev.20261228221005+11ad278e` with SHA-256
`dc9dd828a7a5fb660a56935550da0411f7a8db76c6bc4fb1fda12497d4aaabe0`.
Keep `out/sm3/review-64/candidate/package` in the primary checkout while
this version is installed. The previous package is in
`out/sm3/field-28/candidate/package`. The installation receipt, backups
and dry runs are under `out/sm3/review-64/candidate/installation`.
Windows Defender cleared the archive and 2,718 unpacked files. The
loader changed 67 files and added 16, retaining the other 54 package
decisions and 47 enhancement archives. A second deployment plan was empty.
After the game closed, `nlctl verify` accepted the archive, `status --verify`
found no drift in the 4,300 deployed files, and activation still selected
the tested runtime. The local [installation tools](../../loader/cli/README.md)
and their JSON results are recorded in `candidate`.

## Focused checks

The isolated 4K menu test clicked the actual HTML buttons and started
Construct in Source. The next run started with both panels visible and
RTX selected. Only the lab had the click driver. The [measurements](../RESEARCH.md#renderer-profile-and-effect-checks-28-december-2026-utc)
cover the two upscalers, both frame generators, glass, water and impacts.
The final runtime passed 17 native tests using the package's runtime
dependencies. The binding check found zero mismatches in 734 declarations.
The hotloader passed six damage, hardware skinning and stream tests.

The field runs use the real add-ons and the existing 3840 × 2160 settings.
The controller recorded the submitted renderer, shader pair, scene size
and interpolation. Separate pixel checks covered text and backgrounds.
In `runs/agency64`, 24 samples included 9 spawn-menu and 6 console
captures. Both sets passed. Fourteen moving-camera samples in each
renderer showed no changes to the fixed text area. The runtime confirmed
8,348 interpolated Source frames. Source material loading took 8.42 s
and the return to RTX took 5.56 s. The process exited normally with
no Lua error. Settings were compared on return, including the live
RTX profile and disabled MSAA.

In `runs/construct64`, all 32 samples passed, including 9 spawn-menu
and 6 console captures. Each of the 234 remaster texture bindings came
back. The mirror was active in Source. Water had its native reflections
and underwater view, then regained its six traced material overrides.
The three moving-camera sequences each had 14 stable text samples. Two
Source visits confirmed 10,846 and 2,534 interpolated frames. Disconnecting
in Source kept the selection on the home page. The next launch showed
both panels and selected RTX.

In `runs/flatgrass64`, 22 samples covered two more round trips. All 17
texture slots were restored, all 9 spawn-menu and 10 console captures
passed, and the runtime confirmed 4,228 and 2,302 interpolated frames
in the two Source visits.

The three runs had 882 mounted Workshop add-ons, five Source visits
and four in-game returns to RTX. The fifth exit was a disconnect from
Source. MSAA stayed off throughout the 78 samples. All 39 values
checked on return matched the starting values. The 70 text samples
stayed fixed over moving scenes. Each run exited normally with zero
Lua errors. Agency and Construct recorded a quiet machine. Flatgrass
ran with other work in progress. The material changes took 4.94 to
9.22 seconds in game, excluding map exit.

GMod archived an explicit `mat_queue_mode 2` on the first run. After
the last disconnect, the game applied the original settings with the
default for that previously absent key. The final configuration file
matched the pre-Agency backup byte for byte. The registry still reported
3840 × 2160, level 95 and disabled MSAA.

`out/sm3/review-64/Renderer-review.html` in the primary checkout opens
52 local frames grouped by scene. Keep it beside `runs` and `lab`. The
screenshots are private and stay out of the repository.

## Scope

These checks cover this hardware and the tested maps. Material rebuilds
can still pause the game. The previous first-frame driver failure and the
separate XuanFang model reload remain documented in the earlier report.
Leave this branch open for review. No merge, release or Workshop upload.
