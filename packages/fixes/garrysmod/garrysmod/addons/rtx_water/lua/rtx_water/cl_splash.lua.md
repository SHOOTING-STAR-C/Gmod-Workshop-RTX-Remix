# cl_splash.lua

RTX Water's clear water in the air, all of it flown by the native core: the player's settings for it, the
drops and strings of water that Lua adds (what runs off a body, bullets, blasts, water that is coughed up), and
the calls to `cl_white.lua` and `cl_mist.lua` for the white part. `P.Draw(inWater)` draws the parts that are Lua's;
`inWater` is for the cameras of Source's water, which show only what is in it (true) or over it (false). For other
add-ons: `RTXWater.Spit` and `RTXWater.Touch`. No files, commands or process exit codes.
