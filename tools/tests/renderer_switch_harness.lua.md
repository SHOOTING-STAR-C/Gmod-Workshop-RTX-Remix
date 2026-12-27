# renderer_switch_harness.lua

The fake game for [test_renderer_switch.py](test_renderer_switch.py.md). It runs the actual client
controller with a queued command buffer, a separate renderer acknowledgement, a clock and a frame
counter. It checks the default and saved map choice, older packages, rapid reversals, a stopped renderer,
shutdown, poster work and VR. A Lua-only switch would fail the queued case.

Run `luajit tools/tests/renderer_switch_harness.lua <controller.lua> <case>`. The Python test names the
cases. Inputs are those arguments and the controller source. It prints `PASS` and exits zero on success,
or raises a Lua error and exits nonzero. No game, network or disk writes.
