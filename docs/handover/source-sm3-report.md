# Source Shader Model 3 in the live RTX session

27 December 2026 UTC · Codex · Local branch `codex/source-sm3` in `out/worktrees/rt28`,
package inputs at `0d35b17a6` based on `cd86009b8`. The [runtime fork](../../runtime/README.md)
is on the same branch in `out/r53`. The [field test](#field-test) uses the same archive verified below.
The signed 1.1.1 bootstrap and Workshop item are unchanged.

[Design](../decisions/0599-source-materials-on-the-live-device.md) ·
[Measurements](../RESEARCH.md#source-shader-families-on-one-device-27-december-2026-utc) ·
[Panel probe](../../tools/qa/renderer_switch_probe.lua.md) ·
[Previous switch](renderer-switch-report.md)

## Use

Open **Q → RTX Remix → Start here** and uncheck **RTX path tracing**. The same
control is on **Common Remix settings**. At level 95 the status line shows **SM 3.0**
after both 3.0 programs draw a world surface. A player who selected level 90 sees **DX9**.
Check the box to resume path tracing. The console equivalents are `nativeloader_rtx 0`,
`nativeloader_rtx 1` and `nativeloader_rtx_toggle`. The choice follows the player
across maps until the game exits. A material rebuild can pause the game for several seconds.

## Verified build

The primary checkout's `out/sm3/verified/package` holds
`gmod-rtx-remix-0.0.0-dev.20261227103717_eeaf2406.gma` (3,779,904,175 bytes).
SHA-256 `907f76db592ccaa70373719007bb02182b5fbc5620f51ea551ca8afe8d0ef7d2`.

- Guard commits `db620465d` and `3db74259e` select registered shaders, refresh
  materials at an idle frame boundary and retire the old world lists. Commit `0977175e0`
  keeps the DX9 shaders on level 90 and separates shader selection from the actual
  program pair on the submitted scene. Both guard binaries were rebuilt, imported
  and recorded in [pins.json](../../tools/ci/pins.json).
- Runtime commits `0eae0bc62`, `c562eeb3e`, `5a80192ed` and `d4761993e` correspond
  to patches 0210–0213 (0211–0214 since `main` took 0210 for depth of field). They
  supply the camera and depth for reconstruction, preserve the pre-weapon HDR copy, reset FSR interpolation on the correct frame and report
  an observed SM3 world draw through the presentation status. The release
  build checked 733 shader declarations with zero mismatches. The 16 tests in
  `out/sm3/native04.log` include `test_source_camera`. The runtime SHA-256 is
  `4fa3e5a4e31b584ac3cf15c1d81c971c4611d4610226499ac6ca7b62b196bd00`.
- The [client](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua)
  restores the map cameras, water and shadows once per transition. A reversal waits for both
  the queued settings and an acknowledged traced frame. The material pipeline discards obsolete
  spawn work while Source renders and scans live entities when tracing resumes.
  The [Hotloader](../../packages/model-hotloader/source/source-shaders-20261227.patch)
  retains the character and changes the geometry and shadow passes.
- The archive passed `tools/build_package.py --require-nlctl`, `nlctl verify`, and independent
  SHA-256 and CRC checks on all 2,698 payloads, the manifest and the trailer. Compared
  with the published switch, 30 payloads changed and two underwater overrides were
  removed. Defender scanned the archive and its 2,700 extracted files without a
  detection. See `verified/{build.log,nlctl-verified.json,payload-checked.json,av.json}`
  under `out/sm3`.
- The package input fingerprint starts with `eeaf2406`. The [Lua harness](../../tools/tests/renderer_switch_harness.lua.md)
  checks 4,368 reversal schedules with staggered material and presentation responses.
  The old controller failed the acknowledgement check. The controller extracted from
  the new archive passed it. Git LFS and the indexed inputs of all four changed parts
  passed verification, including decompressed payload hashes.
- `tools/test.ps1 -Config Release` finished with `All checks passed.` in
  `out/sm3/gate05.log`. All 64 native targets passed. The four Python suites
  reported 3,903 cases in total, with 19 skipped and no failures. The engine
  guard's 119 individual cases include three world-list tests.

## In-game checks

Each packaged run used an isolated, depot-verified copy, a hidden desktop and the
shared PoC lock. The test driver checked the archive before launch, its active version,
and the hashes of the runtime and both guard modules actually loaded by the game.
For evidence of SM3, look for `[Source raster] world draw with VS 3.0 and PS 3.0`
in `remix-dxvk.log`. The runtime checks both shader versions on a perspective,
depth-writing main-buffer draw. The panel probe also checks the wall and drum
materials, DX9 water, the normal textures and restored settings. A reported
DirectX level alone cannot establish which shaders ran.

The three deployment records in `verified/deployment-*.json` match all 2,698 hashes in
that manifest. After play, 2,697 files in each install still matched byte for byte.
The only change was the [ToPBR output](../decisions/0013-rtx-only-addons-hidden-without-rtx.md)
`~gmod_topbr/materials.usda`, regenerated as a 92-byte empty layer in all three games.
The two former water overrides were absent in all three.
A fresh `tools/steam/verify_install.py` pass checked 2,902 public, 2,861 dev and
2,879 x86-64 depot files. All 8,642 matched the respective Steam manifests, including
the user-config entries. The reports are in `verified/depot-*.json`.

All 14 packaged runs exited normally, restored settings and logged zero Lua errors.
They recorded 77 window captures and 42 visits with a paired SM3 world draw.
The two deliberately lower-level runs reported none. Some successful sessions
had other work on the machine. Timing figures below come from a quiet run.
See `out/sm3/game/runs` and `out/sm3/verified/checked-sessions.json`.

| Build and runs | Observed result |
| --- | --- |
| Public 27128702, `legacy90b` | The player-forced level stayed at 90. Native DX9 materials and HDR water restored the light on the ground. Mean RGB on the same region as the earlier dark trial reached (104.54, 114.22, 69.36). No paired SM3 indication. |
| x86-64 27102206, `xmenu06` | A quiet run of both menu panels, rapid requests, commands and the spawn icon. The new `observed_sm3` flag was true on all four Source samples and false on all four RTX samples. Two sustained visits had confirmed world draws. Normal shutdown. |
| Dev 27327625, `devmatrix05` | Ten steps at 1920 × 1080. DLSS at 960 × 540 with DLSS-G produced 244 successful interpolations. FSR at 1129 × 635 with FSR generation produced 318. The native and mixed visit counted 1,127 more. The live presenter confirmed both mixed combinations before return to RTX. |
| Public, `turns03` | The [reversal probe](../../tools/qa/renderer_reversal_probe.lua.md) requested Source from inside the water restoration hook. All ten Source visits reported a paired SM3 draw. Every return to RTX cleared the observation. |
| Public, `fx06` | Nine captures through the earlier failure sequence. Mean per-pixel RGB range in the sample fell from 45.83 with colour to 0.06 under the monochrome effect. It was 0.00 with DLSS and on re-entry, then 23.72 on return to RTX. The runtime traced at frame 7,741 and returned to Source at 7,753. |
| Public, `maps06` | The Source choice followed the player from `gm_construct` to `gm_flatgrass`. On the second map the wall and drum reverted to DX6 and DX7 with RTX, then back to DX9 with shadows, DLSS and the 3D sky. Normal exit with Source selected. |
| Public, `gallery04` | Fifteen captures of the props, lake, glass, mirror and underwater camera. All ten Source samples used `Water_DX9_HDR` and the expected normal maps. The mirror was visible in Source and dormant again under RTX. |
| Public, `packagearms04` | Five pistol views, including native, DLSS and FSR. The mean red value in the 78 × 77 region at (783, 474) went from 96.66 before the switch to 96.49 on return. The presenter counted 854 interpolations on the Source visit. |
| Public, `mmdfinal03` | The Hotloader retained the same character through two complete cycles. Native and Lua state agreed on the selected renderer. The Source shadow counter reached 152 and 529 on the two visits. |
| Public, `pane04` | The same 96 × 64 annealed pane continued drawing through native Source, DLSS and the return to RTX. |
| Public, `propcheck04` | A client model and a server physics prop both displayed the translucent glass override. Their normal DX7 materials returned with RTX. |
| Public, `legacy80b` | The player-selected level 80 stayed fixed-function, with lit terrain and no HDR. Both controls and all three snapshots matched that compatibility mode. |
| Dev, `devstress04` | Twelve complete cycles on a quiet machine. At 1280 × 720 the median wait until shaders, shadows, water and visibility agreed was 2.07 s to Source and 1.50 s to RTX. The first switch took 3.72 s. Every Source visit confirmed a paired 3.0 draw. |
| x86-64, `xmenu07` | The second complete panel sequence confirmed two SM3 visits, correct indicator resets, a normal exit and restored settings. |

## Visual comparison

Open `out/sm3/verified/Source-SM3.html` locally. The right side is the new native
Source view. Compare the left side with the previous fixed-function renderer,
vanilla GMod, RTX, DLSS or FSR where available. The viewer uses unmodified PNGs.
The reference props and lake come from `out/rt28/game/runs/stock04`. The earlier
fixed renderer is `out/rt28/game/runs/gallery01` (build `4b4a1949`). The remaining
reference shots are `reference01`, `stockarms` and `stockcharacter03` in
`out/sm3/game/runs`. The imported model's vanilla comparison includes the Hotloader.

On the 1280 × 720 matched camera views, the mean absolute difference from the vanilla
image, over all RGB values on a 0–255 scale, fell from 17.47 to 5.36 at the lake and
from 19.31 to 10.31 for the props. The measurement includes differences in exposure,
filtering, overlays and wave timing. See `verified/visual-metrics.json`.
The eight scenes include 33 original captures. The viewer's embedded PNG digests,
all comparison choices, the divider, reset and layout passed browser checks at
1280, 390 and 330 pixels wide. See `verified/images.json`, `verified/controls01.log`
and `verified/preview-desktop.png`.

## Limits

Individual materials use the shader versions Source selects. Native DX9 water can
use lower-version programs on an SM3 device. The camera supplies motion for static
geometry. Independently moving objects can still leave trails under reconstruction
or generation. These runs used a GeForce RTX 5090. Radeon hardware, VR and arbitrary
third-party shaders were outside the hardware checks. The render guard still filters
unsupported third-party programs. Interpolation counts measure successful dispatches.
They do not measure monitor refresh or delivered frame rate.

## Handover at 2026-12-27 0833 UTC

The verified build above supersedes the original diagnostic checkpoint. The earlier
`out/sm3/package/*_332abc34.gma` predates the cache fix and is **obsolete**. The
initial handoff and public transcript are preserved privately under `out/sm3`.

- The dev run `devmatrix` was inconclusive. Its record shows 38% other CPU use and
  only 5,328 MiB of commit headroom. No cause is assigned. Independent list probes
  on all three engines showed 199 cached entries after the new materials requested
  211. Clearing the idle lists brought the counts into agreement in both directions.
  `layouts02.log` records the C++ matcher accepting each corresponding engine image
  and rejecting the other ABI. The production guard no longer reads internal list
  fields. A missing or ambiguous cleanup keeps fixed materials. The static evidence
  IDs and scope are in `validation/world-list-evidence.json`.
- The original `xmenu02` passed the menu checks and faulted at shutdown on a quiet
  machine. Its dump was retained in `xmenu02/crash-reports`. The saved stack
  (`out/sm3/xmenu02-stack.txt`) shows `vstdlib.dll+0x3b725` on thread exit.
  This identifies the failure site. Its cause remains unproven.
  Both new runs, `xmenu06` and `xmenu07`, exited normally. The first stayed quiet throughout.
- The original release suite's layer fixture, entity-draw fixture and Hotloader
  replay have been updated. The baseline test also reconstructs the old layer and
  checks its prior hash after removing just the two intended settings.
- The intermediate archive `de3ef607` is also **obsolete**. It passed the original menu,
  map and dev matrix, then exited with code 1 in both `fx02` and `fx03` on a quiet machine.
  The new screen-effect test reversed the choice from the very callback that restarted
  the water and material pipeline. Another reload could start without the runtime ever
  returning to RTX. (Corrected on 28 December: both runs had left a dump in the copy's
  `crashes` folder, which the test driver does not collect. Both name
  `materialsystem.dll+0x4b44d`. The reload ran beside the RTX fixes' native material worker,
  which had just been handed all materials of the Source visit. See the
  [facts](../RESEARCH.md#the-crash-of-fx02-and-fx03) and
  [ADR 0641](../decisions/0641-the-fixes-rest-while-materials-are-made.md).) The revised
  controller waits for the fixed shaders, settings and traced frame before re-entry. That made
  the crash less likely and did not remove its cause.
  The [in-game probe](../../tools/qa/renderer_reversal_probe.lua.md) failed on the first
  return with the old controller in the offline harness and passed ten with the new one.
- The intermediate archive `6722071b` corrected the reversal. A separate player-forced
  `-dxlevel 90` trial then showed an overly dark world. HDR lightmaps were present,
  but only fixed shaders were selected. `0977175e0` restores the game's own DX9 shaders
  at that level. The archive comparison with `6722071b` identified exactly seven changes,
  covering the two guards, runtime, companion controller, panel, render guard and halo script.
- An intermediate Release run failed in two installer tests. Defender blocked the temporary
  copies of `winmm.dll` the tests had edited by appending a byte. They now use the
  project's existing, separately versioned update fixtures as data and verify preserved
  bytes by SHA-256. Both [installation](../../loader/proxy/tests/install_tests.ps1.md)
  and [uninstallation](../../loader/cli/tests/uninstall_tests.ps1.md) tests passed their
  focused rerun. No loader code or protection settings changed.
- One early gallery verifier confused capture names with module paths after exit. The
  corrected verifier checks them independently. The rows above use fresh runs.

## Field test

On 27 December 2026 the owner requested this build in their main game, a merge to
`main` and no Workshop upload. A shared [publication hold](../decisions/0362-a-hold-keeps-the-workshop-item-as-it-is.md)
is in place. Keep it until the owner explicitly requests publication.

The only config change was to append the verified GMA to `allow.local`. The Workshop
subscription and the existing local package remain. Loader 1.1.1 applied generation
232 with 28 root replacements, two removed water overrides and a new payload.
All 30 changed hashes matched. `nlctl status --verify` checked 4,282 files with no
drift, `activation` selected `eeaf2406` and the next dry run was unchanged. All 53
other decisions and 47 enhancement archive mounts were retained. The game was left
closed for the owner to launch.

The main checkout's `out/sm3/field` contains the original config, journal, changed
files, older rollback data and `verified.json`. Keep the GMA in `out/sm3/verified/package`
during the test. Generation 231 is the prior Workshop deployment. On a requested
return to Workshop, remove only this candidate from the local list, preserve any
later edits and check the planned source before applying.

The 4K trial used an earlier build. For further iteration run the affected check first.
Reuse evidence for unchanged inputs and reserve the full suite and scans for the
distribution candidate.
