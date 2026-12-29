# 0635. A path traced session does not hold what only Source would use

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Runtime patches ([runtime/README.md](../../runtime/README.md)) and the RTX fixes, package only.
- **Extends** [0283](0283-idle-game-textures-are-released-below-the-budget-too.md) and
  [0518](0518-memory-lies-by-how-long-it-stays.md).

## Context

A map with nothing in it kept about 4 GiB of memory in the game's process. Four parts of that served nothing:

- **Raster pipelines.** Steam keeps one DXVK state cache for all copies and branches of the game. It had grown to 21,000
  states here. At each start the renderer compiled every state whose shaders appeared, 7,900 to 10,500 pipelines. A path
  traced game draws little else than its interface and uses about 150 of them.
- **Prepared variants.** Of the primary rays' shader 44 variants were compiled ahead, also those of radiance caches that
  are not selected, of the debug view and of object picking. A frame can ask for 8.
- **Effect materials.** The RTX fixes opened every material in `materials/particle` and `materials/effects` at each map
  start, 1,251 on a plain install and 2,255 with 835 add-ons, to change some of them. The game then kept their textures
  until the map changed. The change for particles did nothing (`$additive` is a flag, and `SetInt` does not reach
  flags); the other one concerns 41 and 78 materials without a `$basetexture`.
- **Pages of the interface.** The main menu and the loading screen are two pictures of 4096 x 4096 pixels on a 4K
  monitor, 128 MB of video memory, kept for five minutes after their last use.

## Decision

1. **Cached raster pipelines wait** until the game is rasterized (`dxvk.holdRasterPipelines`, on for Garry's Mod). While
   it is path traced a draw compiles the one it needs. The first frame of Source, or of a game with path tracing off,
   has all of them compiled in the background.
2. **Only variants that the selected settings can ask for are compiled ahead.** Another one is compiled when a setting
   changes, or when the debug view or object picking is used.
3. **The fixes read the files' text** and open only materials without a texture.
4. **A picture of 16 MB or more without smaller versions of itself goes after one minute** without use instead of five.
   Opening the menu again uploads it once.

## Consequences

Measured together with [0636](0636-the-standard-skys-clouds-are-marched-where-the-sky-is-seen.md) to
[0639](0639-two-frames-may-wait-while-reflex-is-on.md) and [0651](0651-the-skys-settings-are-read-where-they-lie.md) on
gm_csgoagency with its remaster, from one view, on an RTX 5090 with DLSS Performance. "Published" is the package of
`9735c8ef3`, "pull request" its head `17f07b29e`. "3x" is DLSS Frame Generation with two generated pictures for each.

| | Published | Pull request | Now |
|---|---:|---:|---:|
| **3840x2160**, frames a second | 56.0 | 59.3 | 64.1 |
| shown with 3x | 143 | 145 | 154 |
| 99 % of the frames within, without and with 3x | 22.7 and 25.0 ms | 22.4 and 23.7 ms | 19.9 and 22.8 ms |
| RAM | 4.1 GiB | 4.3 GiB | 2.8 GiB |
| committed memory | 8.4 GiB | 8.7 GiB | 6.8 GiB |
| video memory, without and with 3x | 4.3 and 4.9 GiB | 4.3 and 5.2 GiB | 4.0 and 4.7 GiB |
| **1920x1080**, frames a second | 129 | 126 | 148 |
| shown with 3x | 342 | 339 | 373 |
| 99 % of the frames within, without and with 3x | 10.8 and 11.8 ms | 11.0 and 12.3 ms | 9.8 and 10.8 ms |
| RAM | 3.9 GiB | 4.0 GiB | 2.8 GiB |
| committed memory | 6.6 GiB | 6.8 GiB | 5.3 GiB |
| video memory, without and with 3x | 2.5 and 2.8 GiB | 2.6 and 2.6 GiB | 2.4 and 2.5 GiB |

At 4K these are four launches of the published package, two of the pull request and three of this branch, beside the same
other program that used 17 to 21 % of the card. On a free card this branch showed 78 frames a second and 188 with 3x, the
pull request 183 with 3x. At 1080p it is one launch each on a quiet card, before patches 0246 to 0250. Values of
different days do not compare: one build differs by up to a fifth with what else runs.

**Not every map gets faster.** This one has a sky of its own, whose clouds 0636 made cheaper. gm_construct at 4K has the
Enhanced sky and shows 87 frames a second with each of the three packages, and 199 with 3x. The memory falls there too:
RAM from 4.0 to 2.5 GiB, committed memory from 7.8 to 6.0, video memory from 3.8 to 3.5. At 1080p it shows 190 to 193
with the published package and with this branch, and the game's own ticks set the rhythm: a frame with one takes 5.8 ms,
one without 4.2.

A new part of the interface compiles its pipeline at its first draw, which took 0.2 to 0.7 ms here. After an update of
the graphics driver these few are slower once.
