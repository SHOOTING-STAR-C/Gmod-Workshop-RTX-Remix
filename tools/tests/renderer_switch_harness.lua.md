# renderer_switch_harness.lua

The fake game for [test_renderer_switch.py](test_renderer_switch.py.md). It runs the actual client
controller with a queued command buffer, a separate renderer acknowledgement, a clock and a frame
counter. It checks the default and saved map choice, older packages, rapid reversals, a stopped renderer,
shutdown, poster work and VR. A Lua-only switch would fail the queued case.

The Agency cases simulate the remaster reapplying its sky and visibility settings
each frame. They check handoff, exit, a prior stock choice, an unrelated map,
a replacement instance and a changed flag.

The `tags` cases simulate the Construct and Flatgrass remasters and check binding
order, repeated visits, a timer whose pause returns no value, an already paused
timer, an expired timer, a foreign hook, an error and map shutdown.

Run `luajit tools/tests/renderer_switch_harness.lua <controller.lua> <case>`. The Python test names the
cases. Inputs are those arguments and the controller source. It prints `PASS` and exits zero on success,
or raises a Lua error and exits nonzero. No game, network or disk writes.

The `sm3`, `reversed`, `reenter`, `turnaround` and `leaving` scenarios defer renderer, material and console changes.
They check shader notifications, delayed shadows, and both directions of reversal. The harness
holds the frame counter still after queuing the original settings and checks that neither
tracing nor another Source settings snapshot can start until the frame advances.
It reverses before and after the fixed-material acknowledgement, then stalls the presentation
thread to verify that another Source reload waits for an acknowledged RTX frame.

`timings` moves two reversals across 26 first-click and 24 second-click delays at
seven presentation cadences. The shader acknowledgement and clock can advance at
different rates. Every one of the 4,368 schedules must settle in SM3 and then
restore the original renderer and settings.

The `dx9` scenario activates effects with the native family, delays the observed
3.0 pair and checks that reporting the first pair does not reload materials.

The `launch` and `profiles` scenarios drive the menu preference, independent Source settings and their reset. The harness simulates a direct MSAA edit and rejects any nonzero sample count or quality assigned by the controller.
