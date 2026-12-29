# PR 64 · independent review and corrections

29 December 2026 UTC · OpenAI Codex · `codex/sm3-field-28` · [PR #64](https://github.com/SheepyLord/Gmod-Workshop-RTX-Remix/pull/64)

This pass follows [Claude Code's review](pr64-review-report.md) at `49bfff4fd` and
the [earlier field work](sm3-review-64.md). The reviewed archive was `9bc5d408`.
The new candidate is `0.0.0-dev.20261229194923+c7fd268e`. Its SHA-256 is
`075fe8bf9ab508a08cc0118675794f3ad44aa4f4ad70251801b64b311e479b10`.

## Owner decisions

- Keep the [guest delay](../decisions/0643-the-order-and-the-limits-of-a-switch.md)
  and [second frame under Reflex](../decisions/0639-two-frames-may-wait-while-reflex-is-on.md).
- Remove the blanket guest mirror restriction. Make the view a per-player choice.
- Guard the handling of material edits. A keyword in an unrelated filename cannot
  reserve its edits for tracing.
- Keep the decision history. Follow-up records below supersede the changed behaviour.

## Reproduction and fixes

| Check | Observation | Correction |
| --- | --- | --- |
| [Material writes](../decisions/0652-replay-material-edits-independently.md) | An integer flag followed by a clear interrupted replay. The ordinary error total stayed at zero. | Keep changed bits per view. A non-integer setter replaces the bit mask. Handle each write independently and report errors. |
| [Sample count](../decisions/0653-source-sampling-and-water.md) | The menu waited for successful reconstruction before disabling MSAA. A multisampled world could never produce that frame. | Bit 8 of the runtime's status carries the effective request before submission. Keep the existing bits for confirmed submissions. |
| [Water](../decisions/0653-source-sampling-and-water.md) | The solver produced a wave that a player using manual 4x MSAA could not see. | Resolve colour and depth when the water pass needs them. Keep the player's MSAA when temporal features are off. |
| [Mirrors](../decisions/0654-mirrors-follow-each-viewer.md) | A guest in Source could hit a solid mirror that was invisible. | Filter only the player who needs the extra view withheld. |
| [Model decals](../decisions/0655-keep-model-decals-on-a-shader-change.md) | The material refresh removed blood and bullet marks from every model. | Hold the engine's global clear only for the live reload. Keep per-entity removal and clean-up intact. |

The ordinary engine decals are distinct from the imported model's mask, cut depth
and lining. Those choices are unchanged. No new filter on the content of a model,
blood effect or clothing part was found in the five commits reviewed.

## Direct checks

The test copies ran single-player Construct at 1280 × 720. The first run used a development
folder before the last filename check and build stamp. The second used the final payloads.
Both exited normally. The [test notes](../TESTING.md#regressions-from-the-independent-pr-64-review-29-december-2026-utc)
describe the controls.

- The return that previously kept 5 of 120 tints kept all 120. Six material passes
  recorded zero failed writes.
- From manual 4x MSAA, FSR, DLSS-G alone and Follow RTX each reset MSAA and became
  active. With both features off the 4x choice remained. The same pressure pulse
  changed 14,142 pixels at the impact site, up from 47 in the old manual MSAA case.
- A real bullet hit a crate in each renderer. Additional blood and impact marks
  carried over. A second session checked a citizen and a ragdoll through eight
  round trips. Their marks survived six consecutive visits to RTX from Source.
  Clearing the marks worked from both views.
- The packed archive ran on two clients on one computer, public build as host
  and development build as guest. The first run confirmed switching but the
  server lacked a mirror readback method. For the second run the private test
  host allowed client Lua for observation. It recorded the non-dormant mirror
  count on each client and the host's calls to the filter. A final run repeated
  the same transitions at the normal `sv_allowcslua 0` setting. The host observed
  the same filter changes without running any guest-side test Lua.

| Host | Guest | Host mirrors | Guest mirrors |
| --- | --- | ---: | ---: |
| RTX | RTX | 0 | 0 |
| RTX | Source | 0 | 1 |
| RTX | Source with RTX queued | 0 | 1 |
| Source | Source with RTX queued | 1 | 1 |
| Source | RTX | 1 | 0 |
| RTX | RTX | 0 | 0 |

## 4K field game

The installed client ran both maps at 3840 × 2160 with 882 mounted Workshop add-ons.
Both sessions started and ended in RTX. A paired VS 3.0 and PS 3.0 world draw was
confirmed in each Source visit. Each used full-resolution DLSS and DLSS-G, with
MSAA and quality at zero. Each exited normally and reported zero Lua errors.
Both ran alongside other work, so neither counts as a quiet-machine crash test.

| Map | Samples | Settings restored | Generated Source frames | Material refresh to Source / to RTX |
| --- | ---: | ---: | ---: | --- |
| Agency | 32 | 42 | 7,680 | 5.203 s / 2.078 s |
| Construct | 22 | 43 | 8,646 | 5.562 s / 1.985 s |

All 18 spawn-menu and 12 console captures passed. The fixed text stayed in place
through 56 moving-camera samples and all 120 tints survived every stage. On Agency
two controlled hits in RTX and two in Source left four openings in the same garment.
They were visible on return and disappeared on clear. Construct restored all 234
remaster texture bindings. Its mirror, surface reflections and underwater view were
visible in Source. Both the reviewed package and this one logged an existing missing
`nature/water_warp01_dx8` fallback. The stock material names it below DX90.

The private listen test had left a nondefault `sv_allowcslua` in the shared game
configuration. Construct ran with it at zero and restored the pre-test file byte for
byte. [0656](../decisions/0656-restore-the-private-listen-test-setting.md) covers the
test-driver correction. The original user configuration still controls model decals in RTX.

## Package and evidence

All 2,744 listed file hashes matched the final test staging folder. Seven files
changed relative to `9bc5d408`. The three binaries, three companion scripts and
one server script travel together. The binding check covered 735 declarations.
The package runtime passed 136 CPU and 23 GPU cases, excluding the separate
NGX memory benchmarks. Defender cleared the archive and 2,746 unpacked files.

All 66 Release CTest cases passed. The first Python run found two fixtures
without the full caller and map paths and one expectation for the old frame
generator condition. After correcting those and adding the cleanup and MSAA
cases, all four Python suites ran in parallel groups. Of 4,070 tests, 4,052
passed and 18 were skipped. Repository conventions and native module records
passed as well.

The local checks, backup and archive live under `out/sm3/pr64-final` in the
primary checkout. Keep the archive in `package` while it is selected. Open
`Final-review.html` there for the private comparisons. The earlier controls
are in `out/sm3/pr64-independent`. These folders stay outside Git.

The field loader remains at 1.1.1. Generation 247 replaced 99 root files and
one runtime payload and added 28 files relative to the prior field package
`3547730b`. The original files are under `installation/original`. The other
54 package decisions and 47 enhancement archives stayed the same. Verification
found no drift in 4,328 managed files and no pending deployment changes.

## Scope

The older server package still controls what it transmits until updated.
The game must have model decals enabled to draw them. A changed engine interface
falls back to the game's normal global clear. Simulated water keeps the original
shoreline. The previous review's limits on other GPUs, VR hardware, compressed
maps and testing on two separate machines still apply.

Leave the PR open for the owner. The local hooks on `main` can publish the
Workshop item, so merging and publishing remain separate owner decisions.
