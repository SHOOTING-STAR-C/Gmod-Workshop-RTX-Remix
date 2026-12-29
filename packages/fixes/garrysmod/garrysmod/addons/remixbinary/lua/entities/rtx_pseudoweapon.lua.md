# rtx_pseudoweapon.lua

The client shadow copy of the local weapon for Remix. GMod creates it from the current weapon
when the player enables the copy. Its render override uses private texture copies and follows the
weapon's pose. It skips drawing in Source mode, where those meshes would appear in the player's
view. The game manages its lifetime and removal. No stand-alone command or exit code.
A change of renderer makes every material anew, without the texture that Lua gave it. The companion
writes it again before the first traced frame, as it does every value that Lua has set.

Client shadow helper for the local weapon. Its carrier only provides bones. The child
owns its material override and checks the current camera, weapon class and model again
at draw time. Model changes invalidate the copied textures. Lighting and material
overrides are released on a failed draw. The RTX add-on creates this entity when enabled.
No standalone command or exit code.
