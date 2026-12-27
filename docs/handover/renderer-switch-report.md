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
was verified against 2,902 files in build 27128702. The reference captures from `vanilla02` are in
`out/rt28/game/steamapps/common/Vanilla28/garrysmod/data/nl28_stock_*.png`. The Windows capture of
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

## Distribution

This is a local candidate. Retain the separate branch and keep the real game on its Workshop install
until the owner chooses a rollout. The checks and package are local. No issue comment, public branch,
loader release or Workshop publication was requested for this work.
