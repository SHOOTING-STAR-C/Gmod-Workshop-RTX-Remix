# glass_look_harness.lua

Checks [`shape.lua`](../../glass/addon/lua/nlglass/shape.lua.md) under plain LuaJIT on real fractures (120 panes, one to seven
hits each by bullets or bodies): what stands is drawn whole (the faces' area is the cells'), every triangle is finite, has
unit normals and runs clockwise seen from outside, each crack hangs together with a hit or a hole, a shard is about as large
as its piece, neighbours share the bent line between them, nothing moves on the frame, and ribbons and stars keep to their
places in the picture.

```powershell
luajit tools/tests/glass_look_harness.lua glass/addon/lua
luajit tools/tests/glass_look_harness.lua glass/addon/lua source
```

Mode `source` runs [`client.lua`](../../glass/addon/lua/nlglass/client.lua.md) and [`look.lua`](../../glass/addon/lua/nlglass/look.lua.md) with cracked, frosted and wired panes under
doubles of the engine. The path tracer gets its own textures and none of the light's work. In Source every pane before the eye has a lit material and the light of its own place, asked once a second
at rest, and one that moves with its entity has a light that follows without a jump; near ones are drawn once more for each flashlight, four at most; an error leaves the game's models their light; a pane that has gone stays as long as it is told to; and all meshes
are freed.

Prints counts; exit 0, nonzero on a failed assertion. No files, no network. Run by [`test_glass_look.py`](test_glass_look.py.md).
