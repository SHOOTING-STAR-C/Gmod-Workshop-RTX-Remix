# cl_ripples.lua

The water client starts the contact tracker with the map's discovered water planes. It updates the
wave simulation from bodies, drops, explosions and shot events. Source uses the native height field to
displace its reflection and refraction. Only the older Lua solver uses the fallback of up to 32 recent
wakes. Switching renderer never sends the
impulses a second time. Disabling interaction, cleanup or shutdown clears the history. Uses the water
add-on's existing game hooks, timer, convars and shot receiver. No standalone command or exit code.
