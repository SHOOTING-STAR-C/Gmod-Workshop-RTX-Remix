# test_renderer_switch.py

Run `python -m unittest discover -s tools/tests -p test_renderer_switch.py` on the test desktop.
Requires LuaJIT on PATH or in its standard local installation. Without it the test skips. Reads the
[controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua) and runs the
[Lua harness](renderer_switch_harness.lua.md) once per scenario. Only subprocesses and unittest output,
no game or config changes. Returns zero on success, nonzero on failure.

The suite also drives a programmable material system whose response can arrive after a
request or its cancellation. It checks the frame that applies the queued water settings,
a reversal during material restoration and a second reversal while the runtime is still
presenting the preceding Source view.
The timing sweep also checks 4,368 delayed and stalled presentation schedules.

A separate DX9 scenario checks the distinction between shader selection and
an actual SM3 draw.

The Agency scenarios exercise the remaster with both renderer choices and verify
that the stock-mode flag is restored only when the controller still owns it.

The Construct and Flatgrass cases cover texture bindings and the timer that can
overwrite them. A separate LuaJIT run checks that returning to RTX repairs the
console brushes when enabled and never repeats the full particle and effect scans.

The menu fixture checks both close buttons, page reloads, a fresh launch and calls during play or loading. The client cases check the saved Source profile, the two shader families and the single-sample requirement.
