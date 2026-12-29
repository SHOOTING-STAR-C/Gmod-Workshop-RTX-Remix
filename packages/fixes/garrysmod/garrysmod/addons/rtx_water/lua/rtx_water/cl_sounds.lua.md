# cl_sounds.lua

What one hears of a body in water, by its size and speed: on the RTX package's clips (`water.<kind>`, its add-on nlsounds)
or on the game's. `cl_contacts.lua` says when. At most 10 clips in a tenth of a second and 8 loops, and nothing runs while
nothing sounds.

It also listens to the game (`EntityEmitSound`): the game's one splash for everything is left out where one of these sounds, an
explosion tells of a blast near water, and in Source a splash of the game's tells where it has thrown spray of its own
(`R.Splashed` in `cl_ripples.lua`). That is heard with these sounds switched off, too, but not where another add-on answers for the
sound first. Setting: `rtx_water_sounds`. No files, commands or process exit codes.
