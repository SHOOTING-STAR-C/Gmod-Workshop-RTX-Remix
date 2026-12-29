# 0642. Source's finished picture, and what the renderer keeps for it

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Runtime patches 0220 to 0232 and 0244 ([runtime/README.md](../../runtime/README.md)), package only.
- **Changes** [0599](0599-source-materials-on-the-live-device.md) (what ends the scene, and who puts the shader
  constants back), [0600](0600-agency-renderer-handoff.md) (the sizes of the refraction copy) and
  [0223](0223-frame-generation-gets-the-frame-before-its-ui.md) (a frame with anti-aliasing gets its copy too).
- **Goes with** [0637](0637-source-gives-back-the-path-tracers-memory.md).

## Context

With DLSS or FSR the renderer draws Source's world a fraction of a pixel to the side in each frame and puts the frames
together before the interface is drawn. Patch 0211 let every copy of the screen read the world before that.

- A map's colour correction, Lua's screen effects and the glow round a held prop copy the screen and paint the copy over
  it later. So they painted the raw picture over the finished one: the work of DLSS or FSR was gone, and a still view
  shook by half a pixel. 24 of 95 installed maps have an enabled colour correction.
- FSR 3 frame generation did nothing on such maps. It takes a pixel for interface where the picture without the
  interface differs from the screen, and shows the real frame there. Under a colour correction that was nearly every
  pixel, so each frame came twice.
- The world's depth carries the same offset. A prop drawn again over the finished picture missed its own depth on whole
  faces, on others in each frame.
- A visit left its upscaler, its frame generator and their images behind, switched V-Sync off for good when a generator
  had run, and its splashes appeared on the water all at once when RTX came back.
- The loader's recipe for RTX stops the upload of shader constants. Until the menu's Lua ran, everything was drawn with
  constants of zero, so the game's start-up picture was black.

## Decision

1. **Whoever uses a copy of the screen gets the finished picture.** To copy the screen does not end the scene, to use
   the copy does. ARC9 copies the screen before every view model, and what it draws next still belongs to the scene. The
   renderer notes each copy. When one is painted back, read by a draw into another target or by a tool, or when the
   screen is cleared after it, the scene ends first and the same copies are made again from the finished picture. A
   later draw into the scene makes the copies before it old pictures, which stay as they are. While RTX traces, only the
   small copy for refraction leaves the traced scene open. It is known by its size: a square of 1,024 pixels, halved
   until it fits the window, so 256 at 640 x 480.
2. **3D drawn over the finished picture gets a depth tolerance** of just the size of the offset, and the depth of a
   smaller scene is stretched to the screen. The interface is not affected.
3. **Only what somebody reads exists.** Source has the images of the upscaler and the generator in use. When both have
   been off for 600 frames and the water is still, they go. On the way back the renderer releases every upscaler and
   generator that RTX's own settings do not use, after the GPU is idle. An upscaler that neither Source nor RTX uses any
   more goes after 600 frames in Source, too.
4. **RTX's settings and picture are left alone.** Generated frames of Source are presented without V-Sync, but the
   option is not written. The Reflex mode applies in Source's frames too. Foam and rings of the visit are forgotten.
5. **The copy of a frame without its interface has one sample** and is made with anti-aliasing (MSAA) on as well, so
   DLSS Frame Generation starts there too.
6. **The device puts the comparison of shader constants back** when it is created with `d3d9.gmodSourceShaders`, before
   the first frame, and only where the 32 bytes occur exactly once in the game's code. The engine guard looks a second
   time.
7. **The frame generator gets the picture after the screen effects.** Its picture without the interface is copied again
   after colour correction, bloom and Lua's effects, before the interface or a halo. DLSS Frame Generation gets the same
   one.

## Alternatives considered

- **Ending the scene at every copy of the screen** but the one for refraction, as before patch 0211 and in the first
  version of this work: ARC9's guns and the hands lost the anti-aliasing in every frame.
- **Leaving out ARC9's copies in Lua while Source draws:** its reflex sights copy the screen once more after the gun,
  and other add-ons may do the same.

## Consequences

Measured with a small Direct3D 9 program that drives the pull request's DLL and the new one, not with the game (RTX
5090, memory at 3840 x 2160):

| | Before | Now |
|---|---:|---:|
| Shift between two still frames under a colour pass, DLSS / FSR | 0.53 / 0.49 px | below 0.02 px |
| A prop drawn again over the finished picture: share of its pixels that are drawn | 33 to 87 % | 99.9 to 100 % |
| FSR 3 under a colour correction: where the generated frame lies between two real ones | at the real one | 45 to 52 % of the way |
| Memory left in RTX after a visit with DLSS, DLSS-G and FSR frame generation | 785 MiB | 6 to 43 MiB, several runs |
| Given back when Source changes from DLSS to FSR / from FSR to DLSS | nothing | 303 / 473 MiB |
| Source with DLSS-G alone / FSR frame generation alone / DLSS alone, above RTX | 1,000 / 1,679 / 1,240 MiB | 838 / 919 / 671 MiB |

- A gun that is drawn after a copy of the screen looks as without the copy (0.01 % of the pixels differ, 2.6 % in the
  first version of this work).
- 2D that is drawn before the gun still ends the scene: ARC9's customise menu, its options that blur the world (off by
  default) and the game's motion blur. The gun is then right but not anti-aliased. So is what surrounds the lens while
  one aims through a cheap ARC9 scope or a collimator, which paint their own picture from the screen.
- With FSR at Performance up to 1.6 % of the pixels differ between two still frames under an effect. FSR alone changes
  0.4 to 1.1 %.
- AMD's driver cannot stretch the game's depth format. Below full input a glow can be cut there.
- DLSS Frame Generation did not have FSR's fault: its frames lay 43 to 57 % of the way before and after.
- The game draws a screen fade before its colour correction. During a fade FSR 3 shows real frames twice again.
- One traced frame right after the return is almost black, before and after this change.

Not measured: the GPU time and anything in the game. Point 1 costs one more copy of the screen in frames where an effect
uses one, point 7 another while frames are generated, point 2 a copy of the depth below full input.
