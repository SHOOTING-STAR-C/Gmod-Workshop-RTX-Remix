# renderer_reversal_probe.lua

Exercises the [renderer controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua)
when the local preference changes from inside the hook that restarts traced water and the
material pipeline. The preceding Source view uses a monochrome screen effect.

Run the [PoC session driver](../poc_session.py.md) under the shared lock on a hidden desktop
with a fresh single-player RTX package, Sandbox and `gm_construct`. Add
`--addons --lua tools/qa/renderer_reversal_probe.lua --lua-shots 240`. Keep the normal RTX
water and lighting settings. It changes only the session's renderer preference, starts
and ends on RTX, installs temporary hooks and writes console observations. There are no
screenshots or configuration writes by the probe.

Require ten `NL_REVERSAL_SOURCE` and ten `NL_REVERSAL_FIXED` lines, `NL_REVERSAL_PASS`
and `NL_SHOT_DONE`, a normal exit, restored settings and no Lua error. Confirm paired SM3
draws on each visit in the runtime log. A missing marker or `NL_REVERSAL_FAIL` is a failure
even when the process returned zero. The Lua file has no process exit code of its own.

Each visit also checks the second result from `SourceShadersV1` for an observed
3.0 pair. The observation must clear on every return to RTX.
