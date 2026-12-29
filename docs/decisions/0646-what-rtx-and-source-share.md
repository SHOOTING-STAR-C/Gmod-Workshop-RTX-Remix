# 0646. What RTX and Source share, and what each leaves out

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** The RTX fixes' settings and Lua ([packages/fixes](../../packages/fixes/README.md)), the parts that draw
  through Remix, and the companion's menu, package only.
- **Goes with** [0640](0640-rtx-does-not-depend-on-the-switch.md) and
  [0643](0643-the-order-and-the-limits-of-a-switch.md).
- **Changes** point 1 of [0335](0335-the-minimum-specification-and-gmods-warnings-under-rtx.md): six of GMod's warnings
  are left out in an RTX start, not eight.

## Context

At DirectX level 95 the game writes its own table of settings into every session, RTX's too. That brought more lights on
each model, more grass and a second drawing of the whole map for the depth buffer to people who never switch. Other
settings cannot differ between the renderers at all: when one of them changes, the game reads all its materials once
more. And much of the package draws only through Remix, or was made for its picture, so in Source it was missing or in
the way.

## Decision

1. **Settings that reload the materials have one value for both renderers:** `mat_specular` 1, `mat_bumpmap` 1 and
   `r_flashlightdepthtexture` 1. `mat_reducefillrate`, `mat_softwarelighting` and `r_waterforceexpensive` reload them
   too. The switch touches none of these.
2. **All others have in RTX the value they had before the switch:** `r_worldlights` 2, `r_fastzreject` 0,
   `r_dynamiclighting` 0 (`autoexec.cfg`), grass up to 2,048 units (Lua, because the client writes `cl_detaildist` again
   at each map start). Source gets the game's own values back.
3. **A material with two looks keeps both in one file.** What Source needs stands in a `">=dx90"` block: the script and
   the stars of the painted sky, the reflection of the chrome material. The reader of material files hears level 80
   while RTX is selected (0640), so RTX sees the file as it was.
4. **What Remix draws gets the game's own means in Source:** lamps and the MMD flashlight a projected texture, lights
   their glow, linked Seamless Portals the add-on's own drawing, maps their painted sky.
5. **What was made for the traced picture rests in Source:** the custom renderers of Performance Mode, the patches of
   ARC9 and MW Base, the scans for categories, the marker at the first spawn point, the stand-ins of the Poolrooms
   remaster.
6. **Mirrors** (`func_reflective_glass`) are never sent to another player, whose computer may be path tracing. The host
   gets them only while Source draws.
7. **GMod's warnings.** The session has specular reflections and bump mapping on now, so GMod's warnings about them are
   real and stay. The four about shaders and HDR, the one about the DirectX level and the one about multicore rendering
   are left out as before.

## Consequences

- RT lights, the RTX sky and weather, PBR materials and lens effects belong to path tracing and are not in Source.
- In Source the scopes of ARC9 have no distortion at the edge and nothing blurs while aiming.
- `r_dynamiclighting` is a cheat variable. In a New Game, or on a server without `sv_cheats`, it is back at the game's
  1.
- A guest of an RTX host bumps into a mirror without seeing it. On gm_construct it stands right before a wall.
- `mat_specular` 1 costs RTX a few MiB of masks that nothing reads (all 406 of the game together are 65 MiB). It would
  also draw 16 of the game's materials twice (`$multipass`), and the fixes take the second drawing away while tracing.
- A linked portal seen in Source takes video memory until the map ends: 50 MB at 1920 x 1080, 88 MB at 2560 x 1440, 199
  MB at 3840 x 2160 (computed). Lua cannot give a render target back.

Tested without the game, each with the real scripts in a stand-in.
