# cl_ripples.lua

The water client starts the contact tracker with the map's discovered water planes. It updates the
wave simulation from bodies, drops, explosions and shot events. The Source renderer draws expanding
wakes from up to 32 recent disturbances over the original water. Switching renderer never sends the
impulses a second time. Disabling interaction, cleanup or shutdown clears the history. Uses the water
add-on's existing game hooks, timer, convars and shot receiver. No standalone command or exit code.
