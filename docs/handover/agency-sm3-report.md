# Agency in the field game

27 December 2026 UTC · Local branch `codex/agency-sm3`, based on `3fbae6bf6`.
The owner reported an empty spawn menu and the city drawn through the office
on `gm_csgoagency`. They requested a test in the main Steam installation.
The [earlier report](source-sm3-report.md) describes the build they tested.

## Result

The main game now selects `0.0.0-dev.20261227123723+f3abc78e` as a local
override, generation 237 on loader 1.1.1. The archive in the primary checkout's
`out/sm3/agency-release/package` has SHA-256
`76e33537b8345f167547c5311b872089f1ba708630045e8f736ab76cff1402a4`.
Leave it there while the owner tests. The Workshop version remains on hold.

Only two package files changed. [Runtime patch 0215](../../runtime/patches/0215-Restore-GMod-menu-vertices-and-trace-past-the-4K-ref.patch)
from the fork's `28fd064b2` restores the fixed-function vertex shader for
VGUI and keeps tracing through the high-resolution refraction copy. The
[client](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua)
lets Source own the 3D skybox during a switch on Agency. See
[ADR 0600](../decisions/0600-agency-renderer-handoff.md) and
[the measurements](../RESEARCH.md#agency-at-4k-27-december-2026-utc).

## Evidence

The following paths are relative to the main checkout's `out/sm3`. The
owner's logs, original screenshots and backups stay local.

- `agency/user-run` holds the original logs and settings. In `agency/runs`,
  `field01` reproduced the empty menu. `field02` reproduced the city in
  front of the office and helipad. Switching off frame generation did not
  restore the labels. Moving the camera and removing only the city's draw
  showed that the room was still present. `field03` ruled out interference
  from the sampled add-on rendering callbacks. `field04` tested a diagnostic
  runtime with the vertex fix and recorded the early refraction copy.
- `field05` used release code on the hidden desktop in the main game,
  with 882 of 885 Workshop add-ons mounted and 47 enhancement archives.
  The probe clicked the real checkbox and repeated the round trip by
  console. The session saved 16 full-resolution window captures. Compare
  `shot-01-office.png`, `shot-05-sm3Office.png` and `shot-16-final.png`.
  Check the roof in shots 02, 07 and 10. The same directory's console log
  has `AGENCY_PASS` and the runtime recorded two `world draw with VS 3.0
  and PS 3.0` entries. DLSS used 1920 × 1080 for 3840 × 2160 output,
  with 4,650 and 1,802 successful DLSS-G interpolations. No Lua errors,
  normal exit, settings restored. The two Source material rebuilds took
  9.1 and 6.1 seconds. The two returns took 6.0 and 5.8 seconds.
- [The new pixel check](../../tools/qa/renderer_menu_pixels.py.md) passed
  on shots 03, 04, 08, 09, 13 and 15. It failed on both `field01` menus
  and the five previous `game/runs/xmenu06` menus. The older shader and
  checkbox checks had missed that failure. See `agency/field05-menu.json`,
  `agency/menu-previous.json` and `agency/menu-control.json`.
- `python -m unittest discover -s tools/tests -p test_renderer_switch.py`
  passed the controller cases, including six Agency scenarios and 4,368
  timing combinations. The release build checked 733 declarations with no
  binding mismatch. Three tests failed directly in the Meson directory.
  All 16 passed with the packaged DLL and its dependencies together in the
  runtime layout, including `test_source_camera` (`agency/native.log`).
- `tools/build_package.py --require-nlctl` built the local archive. The
  manifest comparison matched every one of the 2,698 payloads against the
  release files used by `field05`. The archive and per-entry hashes, CRCs,
  `nlctl verify` and Defender scan of the GMA and 2,700 unpacked files
  passed. See `agency-release/payload-checked.json` and `agency-release/av.json`.
- The final deployment exchanged just the test archive in `allow.local`.
  It preserved the other local package, subscriptions, bootstrap files and
  game settings. `nlctl status --verify` found zero drift across 4,282 files.
  Activation chose the tested runtime and the next dry run was unchanged.
  The install receipt, previous config, controller and journal are in
  `agency-release/deployment`. Generation 236 was the prior SM3 local build.
  The Workshop baseline still has its original backups in `field`.

## Next

The game was left closed for the owner's play test. Keep the
[publication hold](../decisions/0362-a-hold-keeps-the-workshop-item-as-it-is.md)
until explicitly released. For a new report, check the exact mode and view
in the saved images first. The repeatable test covers Agency on the field
machine and the indicated menu layouts. This follow-up did not rerun the
full release matrix.
