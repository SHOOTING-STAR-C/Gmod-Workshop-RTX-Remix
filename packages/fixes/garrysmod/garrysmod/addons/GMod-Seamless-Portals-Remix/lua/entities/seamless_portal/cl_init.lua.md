# cl_init.lua

Client drawing and lifecycle of Seamless Portals. `seamless_portals_drawdistance` controls only the local portal
render distance and is now a saved client-local ConVar, not player userinfo sent at join. The add-on's separate
portal tool settings still use their server-backed tool protocol when a player uses them.

A portal that Remix does not show ([cl_remix_portals.lua](../../autorun/client/cl_remix_portals.lua.md)) draws its frame and
the picture of the other side itself. The picture is a rectangle on the screen, cut out by the stencil of the opening. While
Source draws the map (`NativeLoaderRasterActive`) it is instead a quad in the 3D view that covers the same pixels, with the
same material: the renderer takes the first draw in screen coordinates for the HUD and finishes the scene there, so whatever
came after a portal would have no anti-aliasing and, at a reduced resolution, only a coarse depth to be hidden by. The
frame's mesh has no normals, as in the original add-on, so Source has no light for it: what is left is the texture's own
glow, which is nearly black.

Loaded as the portal entity's client file. Inputs are portal entities, camera and local draw settings; side
effects are local rendering and client hooks. No standalone command or exit code.
