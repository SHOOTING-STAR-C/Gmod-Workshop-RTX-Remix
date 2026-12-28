# cl_white.lua

Loaded by the water client. Converts impacts, blasts and underwater events into timed spray and bubbles
using the player's effect settings. While Source is drawing, the mesh renderer receives the visible
events and the native water simulation continues. The normal RTX path uses the native queue when
available. No extra commands, files or process exit codes.
