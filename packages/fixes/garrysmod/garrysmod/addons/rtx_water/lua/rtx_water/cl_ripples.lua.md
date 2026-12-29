# cl_ripples.lua

The water client starts the contact tracker with the map's discovered water planes. It updates the
wave simulation from bodies, drops, explosions and shot events. Source uses the native height field to
displace its reflection and refraction. Only the older Lua solver uses the fallback of up to 32 recent
wakes, and only where the game leaves none of its own: under corpses and people that go in and blasts over
the water, not under shots, things, players and blasts in it. Switching renderer never sends the
impulses a second time. Disabling interaction, cleanup or shutdown clears the history. Uses the water
add-on's existing game hooks, timer, convars and shot receiver. No standalone command or exit code.

Source shows the heights of the waves and no mesh of the core or of the Lua solver. So the core is asked
there for its coarsest meshes, 4 cells a side, and for no more than the player's rate of updates while its
drops fly. The heights it tells the renderer are the same, bit for bit. Ultra keeps its 32 cells, with which the
core also simulates finer waves. The Lua solver tessellates nothing. From the switch's word that RTX comes
back the meshes are made as RTX needs them.

`R.Splashed` keeps the places of the game's own splashes, which `cl_sounds.lua` hears in Source, for half a second, and
`R.SplashOf` says whether one of them is of a body that goes in now (`cl_white.lua`).
