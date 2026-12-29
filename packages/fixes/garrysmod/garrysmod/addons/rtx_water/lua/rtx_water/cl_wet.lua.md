# cl_wet.lua

RTX Water's wet things: crates, barrels, bodies and the game's own characters, up to 32 at once, told to the
renderer through the native core (`RTXWaterNative.Wet`): how high the water stood on them, which of their parts were
in it, where a splash landed, and how far they have dried. Where they are is told in every frame in which one moved. Only
the path tracer shows them, so in Source everything is looked at five times a second, to keep what is known, and nobody is asked
where it is in between. Setting: `rtx_water_wet`. No files, commands or process exit codes.
