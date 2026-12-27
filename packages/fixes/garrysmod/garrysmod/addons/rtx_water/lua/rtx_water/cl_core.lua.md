# cl_core.lua

Client lifecycle and material management for RTX Water. The water add-on supplies its modules,
settings and map surface information. It saves the original textures and flags, assigns water
categories, starts the native or Lua surface and restores the originals on stop. A change to
Source lighting stops the replacement, including pending refreshes. Returning to path tracing
re-evaluates the current water preference. The recovery record is `data/rtx_water/originals.json`.
Use `rtx_water_status` in the game to inspect it. No process exit code.
