# 0657: Content packs upload through the reviewed publisher copy and are tested on the default branch only

Accepted 2026-12-29, on the user's words below. It widens [ADR 0058](0058-gmpublish-preflight-fallback-recorded.md) to
content packs. For content packs it also narrows
[ADR 0399](0399-releases-checked-on-the-dev-branch-and-scanned-whole.md).

## Context

- A content pack's upload (workshop-content-pack, step 9) ran `gmpublish.exe` directly. This Steam client never
  refreshes `HKCU\Software\Valve\Steam\ActiveProcess\pid`. After a restart that value names a process that is gone,
  and `gmpublish`'s early process-presence check then says "Couldn't initialize Steam!" while Steam runs
  ([pitfall 13](../../skills/workshop-content-pack/references/pitfalls.md)).
- Until now the procedure asked the user each time and, with their consent, wrote Steam's running pid there. That
  happened eleven times from 2026-11-12, the last on 2026-12-29 for a hidden map pack.
- The RTX item's publisher has passed that one check since ADR 0058 with a reviewed copy of `gmpublish.exe`, and it
  writes nothing of Steam's. Pitfall 13 had kept that route for the RTX item only.
- The user, 2026-12-29: "Update the procedure, don't rely on a registry value. If I restart I have to set it
  everytime."
- The same day, before that upload, when a session was about to start the pack on the dev branch's test copy as ADR
  0399 asks for every Workshop upload: "Okay, for enhancement packages you only test on the default gmod branch."

## Decision

1. **One upload route.** `publish_workshop.run_gmpublish(tool, arguments, log)` holds the `gmpublish` call and ADR
   0058's single retry. The RTX item's `upload()` and the new
   [`skills/workshop-content-pack/scripts/pack_publish.py`](../../skills/workshop-content-pack/scripts/pack_publish.py.md)
   (`create`, `update`) both use it.
   - No upload depends on the registry value. No agent writes it or asks the user to.
   - The copy's guards stay as ADR 0058 set them: the reviewed `gmpublish.exe` and `steam_api64.dll` by SHA-256, the
     expected bytes at the check, and Steam's API starting in a read-only probe.
   - A refusal goes to the user. It means a vendor build nobody has reviewed, or a Steam that cannot start its API.
2. **Default branch only.** A content pack (an enhancement package such as a map remaster or a character pack) is
   started before its upload on the default branch only: the PoC or a default-branch test copy, with the RTX package
   players get. No session on the dev branch's copy.
   - The RTX package and loader releases keep ADR 0399's dev-branch start.
   - Every upload keeps Windows Defender's scan of the archive and its unpacked files.

## Consequences

- SKILL.md (its rules, steps 8 and 9, and "Updating an item") and pitfall 13 say so. Pitfall 13's "ask each time" is
  gone, and so is its "the RTX item's only".
- A GMod update that changes the x86-64 copy's `gmpublish.exe` or `steam_api64.dll` makes the copy refuse until the
  new build is reviewed. Both kinds of upload then stop, as the RTX item's alone did before.
- Tests: `tools/tests/test_pack_publish.py` covers the pack script. `tools/tests/test_publish_workshop.py` covers the
  shared call through `upload()`.
