# 0640. RTX does not depend on the renderer switch

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** The [engine guard](../../engine_guard/README.md) and the runtime's device
  ([runtime/README.md](../../runtime/README.md), patches 0228 and 0229), package only.
- **Changes** [0599](0599-source-materials-on-the-live-device.md): when the guard takes part, and that a refusal of the
  switch costs RTX nothing. **Keeps** point 6 of [0246](0246-the-directx-level-servers-see.md) and
  [0367](0367-server-lua-sees-the-shader-support-rtx-has.md), which the switch had undone.

## Context

For Source's shaders the game's device now offers shader model 3 at DirectX level 95. Remix traces fixed-function draws
only, so every RTX start depends on the guard: it has to give each material its fixed shader.

- Sixteen checks stood before that, most of them for the live switch alone. When one refused, the whole start showed an
  untraced picture, or a black one. By the code that happened with render patches switched off, with a test option and
  in starts without the menu (`-nochromium`, a join right at the start). An update of Garry's Mod could do it to
  everybody.
- Level 95 also reached players who never switch. Combine soldiers lost their glowing eyes, teeth no longer followed the
  jaw, a map's colour correction was painted over the traced picture, fog was missing, and materials whose shader only
  the DX8 or DX9 library has were gone. Lua's shader questions answered true, which 0367 had found to break the menus of
  servers.

## Decision

1. **Two stages.** What RTX needs comes first and alone: the fixed shaders and the answers of point 2, as soon as the
   shader system, the hardware configuration and the two fixed shader libraries are recognised. The live switch is the
   second stage. Its conditions (the engine's frame and reload, the queue check, the world lists, shader constants, the
   runtime's switch, DirectX level 90) take away the switch and nothing else. The first realm that opens does both, the
   menu's or a game's.
2. **While RTX is selected the game gets the answers of the device it had before the switch:** DirectX level 80, no
   shaders, no vertex streams with an offset, no blending in linear light. The game's own libraries and the reader of
   material files also hear that there is no HDR. Who asks is known by the return address. `shaderapidx9.dll` and the
   libraries whose shaders still run programs keep the device's answers (but for stream offsets, which the first one does
   without). The shader API has to: it keeps the state of programs, and a few draws run them with RTX selected too. Told
   that there are none it never sent the brightness that they multiply with, and every window of the spawn menu was black
   until the first visit to Source. One of its functions is told so all the same: the one that turns the fixed pipeline's
   fog off where pixel shaders draw it, for with RTX a map's fog is the fixed pipeline's. The engine's choice of HDR light
   for a map gets the device's answer as well, because the map's lightmaps serve both renderers. With Source selected
   every answer is the device's own. The guard's README has the table.
3. **Shader names.** 145 names exist only in the DX8 and DX9 libraries, the same on the public, dev and x86-64 builds.
   60 are forms of a fixed shader and get that one. 28 are surfaces without a fixed form and get the fixed `Wireframe`,
   which draws their base texture, as the game did on the old device. 57 are passes over the screen and helpers of the
   engine. They keep their programs, and Remix leaves such draws out of the traced picture. One kind is answered
   with nothing while RTX is selected (runtime patch 0247): the quads with which the game counts how much of a glow is in
   view. Path tracing fills no depth buffer, so the count said "in view" or changed from frame to frame, and the map's own
   sun stood or blinked in the RTX sky. Now it is zero, as on the old device, and at once. That holds for every view: with
   the main view's quads left out alone, a scope or the tool gun's camera still made the main view's glows blink, because
   the game keeps one set of answers for both.
4. **A note for the next start.** When even the first stage is refused, nothing can be traced in that start. The guard
   writes `garrysmod/data/native-loader/source-shaders.json` with the reason and the size and time stamp of
   `materialsystem.dll` and `shaderapidx9.dll`. The runtime reads it when it creates the device. For exactly these two
   files it offers no shaders, which is the device RTX had before the switch. The home page and the RTX Remix tab ask
   for one restart. The guard leaves the same note when it cannot have the interface's older materials made again: the
   game makes them before any Lua runs, and part of the interface would be missing from the traced picture.
5. **The check decides about the note, not who wrote it.** A start without shaders repeats every check that a note can
   be about and deletes the note when all pass. So a package that knows the game's new build has the switch again from
   its second start on.
6. **A map may begin at one level and end at the other.** The client counts a reference to the 16 materials of the game's
   own screen effects when a map starts and takes it back when the map ends, both only at level 90 or more. With RTX at
   the start and Source at the end it takes back what nobody counted. So each change to Source calls that function of
   the client once more, to count up. One reference too many only keeps the materials loaded.

## Alternatives considered

- **Giving the note only to the guard that wrote it:** an updated package would then have to know what an older one
  meant, and two copies of the guard could take turns.
- **Keeping the note in `native-loader/` beside the loader's files:** client Lua, a server's included, can write below
  `garrysmod/data`. A forged note takes the switch from one start and leaves RTX as it is, so the guard's own folder for
  reports was kept.

## Consequences

- RTX without a switch meets the device it had. What is left of the new one: pages of HDR lightmaps, HDR light in the
  vertices of static props, `_hdr` sky materials, and about 32 MB for the shadow maps of projected lights (computed from
  their size), which the game makes before the guard is there.
- After a map was loaded with RTX, detail sprites and static props chosen for level 80 have LDR light in Source.
- Someone who changes `mat_dxlevel` in a running game can get darker fog in RTX until the next switch.
- Looking for all of this in the game's libraries took 15 to 50 ms once per process, offline on the three builds.

Without point 6 every picture in Source was the pattern of a missing texture from the third map on, when two maps before
it had been left in Source (seen in the game, 29 December; with point 6 five maps in a row are right). The published
package never had this, because the level there is always 80.

Tested without the game: stand-ins of the game's modules, 109 deliberate breakages that a test noticed each time, and
the recognition on the real libraries of the three builds. The picture, and every start listed above, need the
[game tests](../TESTING.md#game-tests-of-the-pull-request-64-review-28-december-2026).
