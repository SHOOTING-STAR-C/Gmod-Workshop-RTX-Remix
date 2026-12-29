# hotloader_props_render_harness.lua

Loads the Model Hotloader's shipped `props/render.lua` (the path in `arg[1]`) under LuaJIT with the
engine instrumented, prepares a three-material static prop through the file's own Think hooks
(materials, then one mesh per part), and draws it. Fails if anything creates a client entity or
registers an entity class for the pieces, or calls `DrawModel` (the `GetRenderMesh` path that crashed
queued rendering, `studiorender.dll+0x6603b`), if a mesh is drawn outside a pushed model matrix, with
the caller's colour modulation still set, after it was destroyed, or destroyed twice. Checks the model
matrix against the old proxy's placement (rotation, uniform scale, the native render origin), the
flashlight pass, the colour materials (`$color2`, `$alpha`, the translucent flag, reuse, eight colours
per prop with the least recently used taking a ninth), that released meshes are destroyed only after
`P.RetireFrames` frames, and also after the frame counter goes back. Prints
`PASS: static props draw their meshes directly`; exit 1 with `FAIL: <reason>` on stderr otherwise.

Then the RTX package's live switch, with a second prop of six pieces: every created material goes back to what it was
created with, and `NativeLoaderRendererChanged` and `NativeLoaderShaderChanged` run in the controller's order. The
textures follow the game's rules (`client.dll`, `materialsystem.dll`): before each change Lua collects its garbage, a
picture file's texture that no Lua object holds is gone from then on, and `GetTexture` answers nil for a missing one.
Every material must still have its pictures in both renderers, also those of a prop that was removed before a change and
is loaded after it, and each picture is asked for once.
The nine colours of eight slots must be there again in both renderers, and after a change that was taken back while the
game stood still for it (two reloads, `NativeLoaderRendererChanged` alone).
For Source the pieces with a normal map (its own or that of a source material) get meshes with tangents, at
most two milliseconds of work a frame, while every piece stays in the picture; pieces without one, with a flat one or
cut out whole keep theirs. Back under RTX the very meshes from before are drawn at once, the others are destroyed after
`P.RetireFrames` and nothing is read. Also a visit cut short, a mesh the game refuses, geometry the natives no longer
have, a prop let go meanwhile, and one loaded while Source draws. Prints `PASS: static props keep their colours and normal maps through a change of renderer`.
No game or user files are accessed. Run through [test_hotloader_props_render.py](test_hotloader_props_render.py.md).
