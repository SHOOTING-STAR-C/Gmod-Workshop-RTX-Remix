# cl_menu.lua

The Animation Player loads this client script for the motion manager, playback previews
and local dance poses. Its client ragdoll hook lets players pass through a dancer's body
when the server does not keep corpses. No standalone exit code.

Face tracking shares the current view with eye tracking and can run by itself.
The client reapplies its local pose after PAC resets and releases the turn on stop.
