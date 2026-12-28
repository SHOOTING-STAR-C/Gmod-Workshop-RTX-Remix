# sh_ground.lua

This shared module measures a dancer's rest pose and samples foot, knee, hip and hand
support in time-sliced jobs. The server sends the initiating player the same offsets
it uses for the pose. Z offset override removes even intentional jumps and stage
heights. A separate cache entry prevents one mode or an unfinished job replacing the
other. The camera gets a single standing head height relative to the soles, the model
scale, body frame rate and floor gap. A missing measurement uses 64 units. This file is
included by the add-on and has no command or exit code.

Ground lock uses the full correction on the first measured frame so a raised
stage cannot lift the dancer and camera during the ordinary easing period.
