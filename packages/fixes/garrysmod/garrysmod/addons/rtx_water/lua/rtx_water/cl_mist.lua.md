# cl_mist.lua

RTX Water's finest spray: soft white sprites that hang over a splash for a second or two, and blood in the
water (`cl_under.lua`). All of them are one mesh a view, 48 at most, and nothing runs while there are none.
Needs a renderer that lights sprites under the package's sky and the player's light on smoke; without them there is no
mist. In Source a puff takes the light of its place when it is made (`cl_clouds.lua`), the refraction of the
map's water is drawn only if one of them is in the water, and there is no mist where the game throws a splash of its own
(`cl_white.lua`). No files, commands or process exit codes.
