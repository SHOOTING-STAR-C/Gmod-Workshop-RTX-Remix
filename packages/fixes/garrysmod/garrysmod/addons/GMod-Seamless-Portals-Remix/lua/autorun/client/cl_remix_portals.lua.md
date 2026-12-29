# cl_remix_portals.lua

Shows linked Seamless Portals as ray portals of RTX Remix. In each frame the nearest pairs, up to what the runtime reports
(`RemixMaterial.GetPortalCapabilities`), get a portal material, a mesh and a lasting instance each, and count as claimed:
their entities then draw nothing themselves. Further pairs, and all of them with `seamless_portals_remix 0`, stay with the
add-on's own way, a picture of the other side rendered into a texture
([cl_render_core.lua](cl_render_core.lua), [cl_init.lua](../../entities/seamless_portal/cl_init.lua.md)).

**While Source draws the map** (`NativeLoaderRasterActive`) no pair is claimed, because Remix shows nothing then: linked
portals were invisible and still teleported. The add-on draws them itself. What Remix has of them is left as it is. The
first picture after the return claims them again, before anything is traced, moves what has moved and forgets what is gone.
With RTX this costs one look at a global in each frame that has a portal.

**Video memory of the add-on's own way.** It draws into three textures of the screen's size, each with a depth buffer. They
take no memory before such a portal comes into view, and then keep it until the map ends, also after a return to RTX:
50 MB at 1920 x 1080, 88 MB at 2560 x 1440 and 199 MB at 3840 x 2160, a third less while no portal needs the sky drawn
behind it. Lua cannot give a render target back earlier.

Client settings: `seamless_portals_remix` (1) and `seamless_portals_remix_debug` (0, prints what is submitted). Interface:
`SeamlessPortals.SubmitRemixPortals`, `IsRemixPortalClaimed`, `ReleaseRemixPortal`, `ReleaseAllRemixPortals`. No files, no
exit code. Test: `tools/tests/test_render_mesh_entities.py`.
