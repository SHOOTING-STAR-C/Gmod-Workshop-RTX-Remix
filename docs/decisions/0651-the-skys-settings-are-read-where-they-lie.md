# 0651. The sky's settings are read where they lie

- **Status** Accepted 2026-12-29, PR #64 review.
- **Scope** Runtime patch 0246 ([runtime/README.md](../../runtime/README.md)), package only.
- **Goes with** [0635](0635-what-a-path-traced-session-does-not-hold.md).

## Context

The graphics driver kept more than 700 MB of video memory for itself before a map was loaded, and about 280 MB of it went
again some 70 seconds after the map's start. Most of that was **local memory**: what a program needs beside its registers.
The driver reserves it for every thread the card can hold at once, about 261,000 on an RTX 5090, and for all programs
together it takes the most that any one of them needs. The block before the last one stays for a while.

Asked for the numbers (`VK_KHR_pipeline_executable_properties`), it named five of 155 programs:

| Program | Bytes a thread | On an RTX 5090 |
|---|---:|---:|
| Composite with the Enhanced sky | 1,584 | 394 MB |
| Primary rays that follow mirrors, four variants | 944 to 1,120 | 235 to 279 MB |
| The next largest | 304 | 76 MB |

All five hold the Enhanced sky. Its functions get the sky's settings by value, 1,552 bytes with four moons in them, and
pick a moon by a variable. A compiler cannot index registers, so it copies the block into local memory. `[unroll]` on the
loops is only a wish: it did not reach the larger ones.

## Decision

1. **A moon is read from the settings' own buffer** (`numosSkyMoon`), which can be indexed at no cost.
2. **The library's function for a moon's disc gets that moon in the first place of its copy.** With a fixed index the copy
   dissolves into registers. The library itself stays as it is.
3. **A new program is checked for this.** An array that a variable indexes belongs into a buffer. How to ask the driver is
   in [RESEARCH](../RESEARCH.md#the-graphics-drivers-local-memory).

## Consequences

- The five programs need 48, 192, 208, 352 and 368 bytes. On gm_construct at 1080p the driver's own memory is about
  200 MB smaller a minute after the map's start, and the most that the game takes of the card falls from 2,535 to
  2,200 MB. On gm_csgoagency at 4K 3.76 GB are in use once the driver has let go of its old block, against 3.94 to 3.97.
- The values are the same. The Moon, its glow, the sky in mirrors and at dusk look alike in both builds; without clouds
  two builds differ by as much as two pictures of one build (0.33 and 0.31 of 255).
- The saving goes with the size of the graphics card. By its number of processors an RTX 4070 holds a quarter as many
  threads, so there it is about a quarter.
- NVIDIA's radiance cache library brings programs that need about 1,000 bytes. They now decide the size, and they are not
  ours to change.
- The programs are new, so the driver compiles them once more at the first start after the update.
