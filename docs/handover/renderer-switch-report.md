# Renderer switch for issue 28

27 December 2026 UTC. Local `codex/issue28-switch` from `31eff72f2` in `out/worktrees/rt28`.
[Decision](../decisions/0597-in-game-renderer-switch.md) ·
[GitHub issue](https://github.com/SheepyLord/Gmod-Workshop-RTX-Remix/issues/28) ·
[Panel test](../../tools/qa/renderer_switch_probe.lua.md).

## Scope

A package change for an existing RTX installation. The runtime fork commit `0d1161d90` is carried
by [patch 0209](../../runtime/patches/0209-Switch-GMod-to-Source-lighting-with-temporal-upscali.patch).
The client bridge is in `9da5b42ad` and `e02340e54`. The two GPL client modules use the same
[additional source patch](../../packages/fixes/licenses/oversized-skinning/raster-lighting/README.md).
The client choice follows maps until the game closes. The loader and Steam settings are unchanged.

## Evidence

Private logs and captures are in the primary checkout's `out/rt28/game/runs/<name>`. Use
`console.log` for the requested and submitted states and `remix-dxvk.log` for successful frame
generation callbacks. All game sessions use the shared PoC lock and a hidden desktop. The public copy
was verified against 2,902 files in build 27128702. The stock captures are in
`out/rt28/game/runs/vanilla02/nl28_stock_*.png` and `out/rt28/game/runs/stock04/nl28_view_*.png`. The Windows capture of
that unmodified D3D9 window was white, so the reference uses the game's own back-buffer capture.

| Development test | What it established |
| --- | --- |
| `toggle01` | Released runtime and the bare ray-tracing toggle. The map skyline was missing and the selected upscaler never dispatched for the game image. |
| `diag06` | Three reversals after separating shadow activation from visibility restoration. |
| `scene01`, `scene02` | Fixed-camera citizen and props. The average over x 929–992, y 483–601 on the barrel changed from about 200 to 45, versus 48 in the unmodified game, with 8-bit RGB channels. |
| `depth01`, `lake03` | A diagnostic shader verified the mapped plane in the D24S8 depth, then the normal renderer drew screen-space reflections. The diagnostic code is absent from the patch. |
| `ui03` | Eight menu, console and real spawn-icon checks. Four rapid changes, exact settings restoration and `NL_RASTER_PASS`. |
| `high01` | 1920 by 1080 with the high performance and memory profiles. 960 by 540 DLSS and a second switch into DLSS-G with 492 successful interpolated frames. |
| `maps03` | From `gm_flatgrass` in Source mode into `gm_construct`. The new map inherited 0, restored sky and shadows, then accepted 1 and 0 in the same process. Normal exit from Source mode. |
| `pov03`, `track01` | 1080p moving-camera and prop exercise and separate 720p back-buffer captures of the moving prop. Both upscalers and generators ran. |
| `matrix02` | 1280 by 720. Successful dispatches included 383 DLSS-G and 375 FSR interpolated frames in separate runs within the session. Native resolution with generation, FSR with DLSS-G, and DLSS with FSR generation also confirmed. |

The counts describe successful interpolation dispatches. They do not measure frame rate or how
many frames the monitor displayed. The high and low tests used the same NVIDIA GPU. FSR tests
there do not establish behaviour on a Radeon.

## Rejected trials and limitations

Two early private attempts (`view01`, `diag03`) exited with code 1 on a quiet machine when shadows
were enabled alongside visibility changes. There was no matching fault location. Delayed activation
passed the repeated tests. `options01` tried material and lighting changes outside the final design.
The session hung on a busy machine, so its cause is inconclusive. The switch avoids shader-level
changes and material reloads. The first two panel scripts had fixture mistakes. The committed probe
clicks the actual control and requests a real spawn-icon rebuild.

Source mode keeps the Remix device and compatibility shaders. The skyline and rigid prop lighting
are restored, but the stock game's high-end material shaders are unavailable. Off-screen reflections
are estimates. Camera reprojection and a rejection mask cannot reconstruct all independent motion.
A fast foreground prop can show a short trail in interpolated frames.

## Verified package

The [local candidate](../decisions/0597-in-game-renderer-switch.md) is commit `c0b248c9b`.
The only top-level changes in the package manifest from the 1.1.1 distribution are the version
and the files. Four files added, 30 changed, none removed. No launcher changes are needed.

- `out/rt28/package/gmod-rtx-remix-0.0.0-dev.20261227025357_4b4a1949.gma`, 3,779,860,054 bytes,
  SHA-256 `b27a23450716456e13b18f954167f78373fb299b42f9f4f19aaaccf6f600a5e8`.
- `d3d9.dll` SHA-256 `d4d02fed54025b4809754fa0f5b4cde1463c668731bb652ed4bcb97205e2dda9`.
  The build replayed the patch series, validated 232 option keys and checked 733 shader layouts.
- `out/rt28/av.json`. Windows Defender reported the archive and all 2,702 unpacked files clean.
  `out/rt28/checks.json` records the independent comparison of all 2,700 payload hashes with
  the manifest and all 34 changed or new files with the installed bytes on each engine.
- `out/rt28/records/renderer-tests02`. All 15 focused native runtime tests passed with the
  candidate library, its companion DLLs and USD resources together. The standard build-directory
  layout missed DLLs on this machine, and a partial copy missed USD resources. The complete
  runtime layout resolved both. GPU reprojection had a largest error of 0.00021099 pixels.

All six package runs used the released 1.1.1 bootstrap, the same local GMA and no renderer
selection on the command line. Each exited normally with no Lua errors and settings restored.

| Engine | Test | Result |
| --- | --- | --- |
| Public 27128702 | `menu04` | Eight control checks, including rapid reversal and a spawn icon. |
| Public 27128702 | `gallery01` | Seven captures with props, a character and water. See `out/rt28/RTX-Switch.html` for the matched pairs from this run, `stock04` and `menu04`. |
| Public 27128702 | `uhd01` | Automatic settings chose high. At 3840 by 2160 the Source view fed 1920 by 1080 to DLSS. DLSS-G reported 360 and 347 interpolated frames across two separate switches. |
| Dev 27327625 | `dev01` | Ten views. The DLSS-G and FSR generation intervals produced 381 and 376 interpolated frames. A further 1,114 came from native resolution and mixed combinations. |
| x86-64 27102206 | `x6401` | The same eight control checks passed. |
| Dev 27327625 | `stress01` | 24 transitions in one session. All 12 complete cycles restored the renderer, sky, shadows and water state. |

The last test sampled the controller, settings and submitted view every 50 ms. Median time to the
first matching sample was 939.5 ms for Source and 400.5 ms for RTX at 1280 by 720. These
include the deliberate shadow delay. They are not measurements of a GPU stall.
`out/rt28/preview-av.json` also covers the local comparison page, the preview executable and
both released loader files. No test commands are needed to open the preview at
`out/rt28/game/steamapps/common/RTX28`. Its local configuration names the tested archive only.

The exact material-policy inventory flagged the new controller on the first complete run.
The controller constructs no materials or render targets. The inventory now lists the path
as ordinary and tests that boundary. Nothing was added to the production exemptions.
The tested package inputs and archive are unchanged by this test-only correction.

The full rerun (`out/rt28/gate02.log`, `tools/test.ps1 -Config Release`) passed repository
conventions, all 64 CTest cases and 3,882 of 3,900 Python cases, with 18 skips and no
failures. The separate render-guard and switch run passed all 26 cases. The interactive
comparison's controls and the hashes of its eight embedded images were also tested locally.

## Distribution

Released 27 December 2026 at 05:28 UTC after the owner accepted the field test.
[GitHub commit](https://github.com/SheepyLord/Gmod-Workshop-RTX-Remix/commit/ef7d6f3511f0e32dd7282f1a670e2e29def69aca)
`ef7d6f351` adds [the one-time notice](../decisions/0598-renderer-update-notice.md) in seven languages.
[Steam Workshop item 3829070317](https://steamcommunity.com/sharedfiles/filedetails/?id=3829070317)
and its [change notes](https://steamcommunity.com/sharedfiles/filedetails/changelog/3829070317)
were verified. The listing's description, visibility and preview are unchanged.

- Package `0.0.0-dev.20261227043948+9fb3e055`, Steam manifest `6391366681551109161`,
  3,779,871,218 bytes. Defender checked the archive and all 2,702 extracted files.
  The archive and subscription share SHA-256 `8a51b4eddf51c9bab460b6421cfe0dc96820af57fb39f27f35c2e406f97ff563`.
- All 2,700 payload hashes matched. Only the notice and its generated translations changed
  from the accepted local build. The runtime, fixes and loader were unchanged.
- Five fresh sessions on public, dev and x86-64 all exited normally with settings restored and
  no Lua errors. First joins showed the update once. Restarting, loading `gm_flatgrass` and
  returning to the controls showed no repeat. The dev run confirmed both frame generators.
- Windows refused one temporary directory rename during a character packaging test on the first run.
  The test passed ten retries without code changes. The full release rerun passed all 64 native
  tests and 3,883 Python tests with 18 skips. See `out/rt28/ship_gate02.log`.
- After the Steam subscription matched, the field copy's original allowlist was restored byte
  for byte. Loader generation 231 selects the Workshop package. All 4,284 tracked files and
  the 41 new or changed payloads matched with no drift. The loader reused the unchanged runtime
  directory from generation 230. Its name can still include the old version. Check the current
  journal's source and version when diagnosing a report.
- The private receipts are in `out/rt28/release` and `out/workshop/ready/RTX-Switch-9fb3e055`.
  Keep the same cookie key for hotfixes of this announcement.
