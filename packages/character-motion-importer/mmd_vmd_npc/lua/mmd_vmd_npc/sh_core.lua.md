# sh_core.lua

Shared motion helpers run on the client and server. FaceTracking adds a bounded,
smoothed turn to the sampled head using the dancer's eye attachment. It reads the
initiating player's userinfo on the server and the local controls for the local poser.
Paused and missing-target paths give back only the rotation it still owns. No command
or exit code.

The target direction is relative to the current parent pose plus the sampled head key.
Measuring the attachment against the head once prevents a delayed bone cache from
feeding the last frame's correction back into the target.
