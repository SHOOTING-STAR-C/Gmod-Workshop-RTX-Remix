# seamless_portal_renderer_harness.lua

Runs the Seamless Portals' four client files (`seamless_portal/sh_init.lua` and `cl_init.lua`, `cl_remix_portals.lua`,
`cl_render_core.lua` of the fixes part, turned into plain Lua by the caller) together under LuaJIT and changes the renderer
under them, a picture at a time: the `RenderScene` hook first, then `ENT:Draw` of every portal. A Remix API stands in that
writes down what is asked of it.

- **RTX:** a linked pair is Remix's. It gets two materials, two meshes and two instances once, nothing in the pictures after
  that, and the add-on draws nothing.
- **Source** (`NativeLoaderRasterActive`): no pair is claimed, the other side of each portal is rendered and shown in its
  opening, Remix is asked for nothing and nothing is printed.
- **Back:** the first picture claims every pair again. Only a portal that moved in Source is moved, a pair made there is
  made, one taken apart or removed there is gone.
- A runtime without portal surfaces: the add-on draws with RTX too, with its one message, as before.

    luajit tools/tests/seamless_portal_renderer_harness.lua <sh_init.lua> <cl_init.lua> <cl_remix_portals.lua> <cl_render_core.lua>

Prints `PASS: portals change with the renderer`; exit 1 with `FAIL: <reason>` on stderr otherwise. No game, no files written.
Run by [test_render_mesh_entities.py](test_render_mesh_entities.py.md).
