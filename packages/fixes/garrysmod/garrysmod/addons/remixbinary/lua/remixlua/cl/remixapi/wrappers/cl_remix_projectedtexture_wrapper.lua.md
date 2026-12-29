# cl_remix_projectedtexture_wrapper.lua

Gives every light that Lua makes with `ProjectedTexture` a Remix spot light beside it, so that it shines in path tracing
too. `RTXProjectedTextureWrapper.Original` is the game's own function, for a script that wants the game's light alone (a
lamp in Source, [gmod_lamp.lua](../../../../entities/gmod_lamp.lua.md)).

A light that was last updated while RTX showed the map lights nothing in Source, and many add-ons update a light only
when something about it changes. So every light that has been updated once is updated again in Source, the game's own
ones too: after `NativeLoaderShaderChanged`, as soon as the game's shadows (`r_shadows`) have been on for a tenth of a
second. An update while they are off counts for nothing. No files, no exit code.
