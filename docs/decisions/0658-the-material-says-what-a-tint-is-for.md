# 0658. The game's material says what a tint is for, and an iris has the size the game gives it

29 December 2026 UTC. GitHub issue 68.

## Context

**Tints.** A material's `$color2`, or the colour of an entity, tinted a model only in spots with RTX. A fixed-function draw
carries a texture and a tint. The runtime took the texture's alpha for a mask of the tint, in every draw. That is right for
the clothes of the game's player models, whose material says so (`$blendtintbybasealpha`). The alpha of most other models
means something else, mostly how much they shine, and the tint showed where that was high.

**Irises.** A cartoon character's irises were too small. Remix's eye shading sets the size of an iris by
`1 / (1 + 0.5 * scale)`, which was fitted to people, whose irises are about half a unit wide. An iris five times as wide came
out at 58 % of its size. For the newer of Source's two eye shaders (EyeRefract) the iris was also cut out in a circle that is
smaller than the painted one, and laid on the texture that the game uses for the shadow of the eyelids. That texture is
white: the red eyes of a Vortigaunt had white around the iris.

## Decision

**The runtime asks, the engine guard answers** (runtime patch 0252, `engine_guard/source_material.cpp`). For a draw with a
tint other than white, and for an eye of EyeRefract, the runtime calls a function that the process has registered
(`rtxmaterial_SetDescribeDraw`). The guard looks at the material that the shader API is drawing with, and says whether every
texel takes the tint, each by the texture's alpha, or none. The rule is that of the game's shader for models, found with
plates of each kind in Source: `$blendtintbybasealpha` means the alpha, also with `$selfillum`. `$allowdiffusemodulation 0` and
`$notint 1` mean no tint. Without an answer the runtime does as before, which also holds for an older package or another
build of the game.

**An iris is as large as in the game.** The scale is exact for both eye shaders. EyeRefract's iris texture is the whole eye,
whites and all, and is drawn as that, with the pupil as wide as the material opens it (`$dilation`). It is painted as the eye
looks from the front, so the cornea moves it only for a view from the side: magnified by the cornea as well, a pupil that is
0.57 of the iris in the game was 0.74 of it, and is 0.67 now. The radii that bend the normals of an eye were a person's; they
grow with the eye. `rtx.eye.sourceIrisSizeAdjustment` now adds to the width as the game's `r_eyesize` does. Its default went from 0.5 to 0.

## Considered

- **A list of the materials that tint by alpha**, written from Lua as other lists are, would miss every material before its
  first scan, and a material can change this at any time.
- **Another texture factor or blend state as a sign** from the fixed shaders. The fixes' shader library would have to be
  built for it, and every other shader of the game with a tint would still be unknown.
- **No tint by alpha at all** would paint players from head to foot.
- **A tint on eyes.** The game leaves the eyes of a tinted character as they are, and so does the ray tracer.

## Consequences

People of Half-Life 2 have irises about a tenth wider than before, the width the game draws. A material whose alpha is a
mask for shine is tinted whole. Asking costs a look at a few numbers for each tinted draw: a material's variables are found
by name once and read by place after that.
