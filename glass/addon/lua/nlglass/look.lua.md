# look.lua

`NLGlass.Look` (ADR 0550), client only: a pane's meshes and the materials of everything the add-on draws.

- **Materials.** Each kind of surface has a texture of ours (`nlglass/<name>`, 16 x 16) whose only job is a Remix hash; the
  package's Remix mod `nlglass_rtx` has the material behind it ([`tools/glass`](../../../../tools/glass/materials.py.md)).
  Where those files are missing (`Traced` false: a client without the package on a server that has it) the game's own glass
  and a thin white line do. `Material(name)` answers one object a name and turns what older servers and saves name into ours.
- **`BuildGlass(record)`**: what still stands, with its holes, and the walls of those holes. A pane is one unit thick for the
  physics and 7 mm for the eye (`Half`), as window glass is; who asks the tool for a slab gets a slab.
- **`BuildCracks(record)`**: cracks and stars as one mesh and one draw, the white hearts of the impacts as another. Tempered
  glass that still holds shows its hits and no cracks.
- **`Upload(array, count, tint, quads)`** makes a mesh through the mesh library with plain numbers: 0.2 to 0.3 ms for 1,500
  vertices, where tables of vectors took 2.5 to 4 ms. `Now` draws once without keeping a mesh.

- **Rain.** While the package's weather rains (`raining`, set by [`client.lua`](client.lua.md)), a pane of clear or tinted
  glass that has open sky before it (`Exposed`: at most two traces, once a pane) is drawn with drops that run down, upright in
  the world whichever way its axes point.

- A pane behind the eye is still drawn within `BEHIND` (1,500) units: the sun that falls through it is seen on the floor.

Meshes belong to the record; `Release(record)` destroys them.

`Tint(name)`: a glass colour as the number the native world draws a sheet of tempered glass with.

## While Source draws the world

The same meshes have other materials, each pane, hole and piece staying as it is. The path tracer's draws are what they were before there was a switch: nothing below is called for them.

- **`Pass()`**, once a drawing hook: which of the three is on the screen. `source`: Source draws the world with its own shaders (`NativeLoaderDX9Active`). `raster`: a camera, a monitor or a
  scope draws into a picture of its own, or one renderer takes over from the other; there our textures would be dark boards, and `Seen` answers the game's own glass. The switch's flags miss some
  tenths of a second at both ends of a change, so the runtime is asked (`NativeLoaderRenderer.status`) from a change of `nativeloader_rtx` on until it traces again, and otherwise never. That
  Source is asked for is enough: the runtime answers for the picture before, and the next one may be Source's already. `Turned` is told when `source` changes
  ([`debris_grains.lua`](debris_grains.lua.md), which also calls `Pass` at the switch itself: a puff of powder has its colour by `source`, on a map where nothing of glass is drawn too).
- **`Seen(material)`**: what a mesh is drawn with now. In Source our own pictures ([`source_textures.py`](../../../../tools/glass/source_textures.py.md)) and tinted panes, lit as the game lights
  its models (`VertexLitGeneric` with `$model`). A die is opaque, all else is clear glass. Made at the first pass in Source, which is in the pause of the switch.
- **Light.** The engine works out six colours for a place, as it does for its models. `Place(x, y, z)` is the place something shares with all that is near it, a cell of 32 units. (By the
  light in the installed maps, at the 77 of 239 breakable windows where it differs more than threefold, cells of 256 units gave one spot in six more than three times the light it has, or less
  than a third; these do so for one in 140.) `Shine(place, who)` sets its light for the draws that follow. `who`, for something large that moves (all dice in the air, a thing with some on it, a
  pane with an entity): it has a light of its own, which follows that of the places it goes through within some tenths of a second and does not jump.
  - A new place is asked for when it is needed, for 0.3 ms in a picture: how long a question takes is the map's affair. What has to wait has the light of what was drawn before it; the first
    of a hook is always asked for, because there is only pure white before it.
  - Afterwards one after the other is asked, twenty a second, never more than two in a picture, and those whose light has just changed ten times a second. When one of the others has changed (a
    lamp goes out) all are asked in the next pictures, in the same 0.3 ms.
  - `Forget()`, when Source begins: all places are asked in its first picture, for the light of the last visit may be another one.
- **`Lit(draw)`**: everything of one hook. Keeps the engine's own light from the meshes, calls `draw(false)`, gives the light back, also after an error, and calls `draw(true)` once more
  for each flashlight or lamp that shines, four at most. `Tone(at)`: how bright white powder is there.

`render.SetColorModulation` and `render.SetBlend` do not reach a mesh in Source: a tint belongs to the material, and light to the six colours.
