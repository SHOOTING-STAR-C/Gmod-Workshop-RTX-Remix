# cl_remix_light_gain.lua

The flashlight includes this file to obtain the light gain and aiming functions.
Both package parts ship identical Lua so that either one works alone. The functions
compute gain from distances, smooth changes over time and convert colour temperature.
`ShadowBeam` takes the eye, lamp geometry, peak radiance, a clearance callback and
an optional target and surface normal. It passes the eye, proposed position and required
half-width to the clearance callback. It returns the adjusted source, direction,
radius and radiance multiplier. `AngleOffset` turns the direction in camera axes.

The module registers no hooks, changes no settings and does no I/O. It returns a Lua
table and has no separate exit code. The light gain and flashlight harnesses in
`tools/tests` exercise both copies.
