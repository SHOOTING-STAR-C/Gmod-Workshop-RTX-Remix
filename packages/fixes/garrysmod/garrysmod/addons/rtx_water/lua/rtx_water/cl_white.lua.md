# cl_white.lua

Loaded by the water client. Converts impacts, blasts and underwater events into timed spray and bubbles
using the player's effect settings. While Source is drawing, the mesh renderer receives the visible
events and the native water simulation continues. The normal RTX path uses the native queue when
available.

Of a hit there is one splash. In Source the game's own are to be seen: it throws one for every shot, whoever fired and
however far away, for heavy things and for players who dive. `A.Theirs` says so, and RTX Water throws neither spray nor
mist there. What the game leaves without one is RTX Water's: people, corpses, light things, what is
dragged or lifted out, bubbles. A blast in the water has the game's column and RTX Water's white water round it, as
in RTX. No extra commands, files or process exit codes.
