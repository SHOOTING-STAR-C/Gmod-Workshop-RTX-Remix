# cl_core.lua

Client lifecycle and material management for RTX Water. The water add-on supplies its modules,
settings and map surface information. It saves the original textures and flags, assigns water
categories, starts the native or Lua surface and restores the originals on stop. Switching to
Source releases the traced material bindings, categories and options. The camera sees the map's
own water and the current interaction effects. The same planes, wave field, objects and marks
survive. Refreshes keep the engine materials until path tracing resumes. Turning water off or
unloading the map still stops the simulation. The recovery record is `data/rtx_water/originals.json`.
Use `rtx_water_status` in the game to inspect it. No process exit code.
