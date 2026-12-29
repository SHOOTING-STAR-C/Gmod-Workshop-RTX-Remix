# Renderer profiles and live effects

28 December 2026 UTC. Branch `codex/sm3-field-28`, [PR #64](https://github.com/SheepyLord/Gmod-Workshop-RTX-Remix/pull/64).
Extends the [previous field review](sm3-field-28-report.md) and incorporates
the gameplay and depth-of-field changes from `9735c8ef3`.
The [review of this pull request](pr64-review-report.md) corrected it afterwards.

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

## Effects follow-up, 29 December 2026 UTC

The earlier checks missed three visible problems. The Source model batch
drew intact cloth behind a cut. The glass simulation kept grains after a
pane broke but its native meshes only reached RTX. The water plane stayed
alive in Source, where an animated wake did not show the simulated shape.
[ADR 0632](../decisions/0632-source-simulation-draws.md) covers the fixes.

### Current field build

The 1.1.1 loader selects generation 246, local package
`0.0.0-dev.20261228233628+3547730b`, SHA-256
`3e9d85aaf6db22633725b2525b9933abf19c46ca1eb634e39d128ff4125c99aa`.
Keep the primary checkout's `out/sm3/review-64/revision/package` available.
The previous archive remains in `candidate/package`. The backup, deployment
plan and receipt are under `revision/installation`. Nine files changed,
including the runtime, glass and hotloader modules. The loader retained
the other 54 package decisions and 47 enhancement archives. Defender
cleared the archive and 2,718 unpacked files. After both field runs,
`revision/field-verified.json` recorded no drift in 4,300 managed files,
an unchanged deployment plan and activation of the expected runtime.

### Visual checks

The private `out/sm3/review-64/Effects-review.html` opens 95 captures in
15 groups. `Renderer-review.html` now opens the same review. Select a group,
zoom to the detail and step through with the arrow keys. The original PNGs
are available at full size. Each image identifies the field or isolated
client. `Clothing-check.html` compares the backing colours side by side.
Keep all images local.

1. **Clothing.** The isolated stock pistol test used a stationary NPC and
   a coloured card behind the hit. The centre exposed the card in Source,
   and the repaired fabric covered it. The field test on Agency used the
   normal materials and controlled damage calls, with two hits in RTX and
   two more in Source. The openings persisted in both directions. The
   model's own layer or a skin-coloured lining was visible through them.
   Clearing the damage freed all five masks. The library index and asset
   metadata still matched their backups.
2. **Tempered glass.** The Construct test used a bullet trace through a
   new pane. The first fracture sample had 90 plates. All 4,482 settled
   grains were drawn again in Source after leaving for the lake. An isolated
   shot captured large plates mid-fall. That session reached 9,370 resting
   pieces after multiple panes. Source reduces detail on small or distant
   fragments and caches unchanged floor meshes. (The review replaced this way
   of drawing them: [ADR 0645](../decisions/0645-source-is-told-of-loose-glass-mesh-by-mesh.md).)
3. **Water.** The same lake plane received a shot and a separate pressure
   pulse. The shot produced a height range of 8.76 units. Source uses the
   simulation to displace the screen image of the map's own reflection
   and refraction. It keeps the map's shoreline. A separate test injected
   pressure directly into the solver on alternate sides of the view.
   [Pixel measurements](../RESEARCH.md#verifying-what-reaches-the-screen-in-source-28-december-2026-utc)
   confirmed local movement in the right place before and after switching.
   [Reproduction steps](../TESTING.md#visible-impacts-during-a-renderer-switch-28-december-2026-utc)
   distinguish the water response from the splash.

### Field results

On 28 December UTC, both 3840 × 2160 sessions used DLSS and DLSS-G with
882 mounted Workshop add-ons. Both started in RTX, returned to RTX and
exited normally with no Lua errors. Neither was recorded as a quiet run.

| Session | Round trips | Samples | Q checks | Console checks | Interpolated Source frames |
| --- | ---: | ---: | ---: | ---: | ---: |
| `runs/liveeffects65` on Construct | 3 | 37 | 9 | 6 | 6,768 |
| `runs/agency65` on Agency | 1 | 32 | 9 | 6 | 4,682 |

The runtime confirmed a VS 3.0 and PS 3.0 world draw on each Source
visit. Both MSAA values stayed at zero. All 234 remaster bindings returned
on Construct. All 39 tracked settings matched on Agency, where the text
region remained steady across 28 moving-camera samples. Both sessions
restored the saved settings. The final configuration matched the original
backup byte for byte. In-game material reloads took 6.30 to 11.13 seconds.

### Follow-up checks

The repeatable [water probe](../../tools/qa/renderer_water_probe.lua.md)
ran from a fresh RTX start on 29 December UTC. In `lab/probe65a` all 13
stages passed. The three Source pulses changed 11,879 left, 11,574 right
and 12,792 left pixels at the impact sites. The opposite regions changed
by 602, 31 and 534 pixels. Substituting a still frame, a pulse on the
wrong side or a renderer change each failed the image check as expected.

All 64 Release CTest cases passed in one run, including the glass snapshot
tests (today `test_source_view.cpp`). The runtime passed 18 tests and the
hotloader passed six. The focused Python run passed 264 tests and skipped the optional debug-module
check. The source and module records agreed. The broader Python run on the
preceding revision had 3,945 passes and 18 skips.

## Previous installation, 28 December 2026 UTC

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

## Previous checks on `11ad278e`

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

`out/sm3/review-64/Renderer-review-11ad278e.html` in the primary checkout opens
52 local frames grouped by scene. Keep it beside `runs` and `lab`. The
screenshots are private and stay out of the repository.

## Scope

These checks cover this hardware and the tested maps. Material rebuilds
can still pause the game. The previous first-frame driver failure and the
separate XuanFang model reload remain documented in the earlier report.
Leave this branch open for review. No merge, release or Workshop upload.
