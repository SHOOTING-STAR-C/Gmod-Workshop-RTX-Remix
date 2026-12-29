# 0638. System memory comes in small blocks and goes when it is idle

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Runtime patch ([runtime/README.md](../../runtime/README.md)).
- **Changes** point 2 of [0518](0518-memory-lies-by-how-long-it-stays.md).

## Context

In an empty map at 4K the renderer had 900 MB of system memory from the driver, and used about half of it:

- A block of 128 MB for uploads stayed because one staging buffer of 4 MB lay in it. The blocks of 64 MB for the copies
  of game textures were between 6 and 90 % full after the copies that nobody needs had gone.
- 96 MB were there for loading replacement textures, also when nothing had been loaded for minutes; 96 MB in three
  blocks for the vertices of each frame's draws, of which a frame fills a small part; 32 MB for the constants of a few
  dispatches.
- NVIDIA's driver kept 911 MB of its own. Much of it is the working memory of its shader compiler: after a start with 4
  compiler threads instead of 30 it was 702 MB, with one 594 MB.

ADR 0518 kept uploads in blocks of 128 MB, because smaller ones asked the driver 84 times in a session, up to 14 ms
each. Measured by itself, the driver needs about the same time for a megabyte in blocks of any size: 256 MB take 13 to
50 ms altogether, one block of 16 MB takes 1.0 to 1.1 ms (median) and one of 128 MB 5.6 to 6.2 ms.

## Decision

1. **All system memory comes in blocks of 16 MB.** Up to 128 MB of empty blocks wait five seconds for the next burst of
   uploads and then go back.
2. **The staging memory for replacement textures** is made at the first texture and goes after 20 seconds without one.
   The next texture waits for it on the loading thread.
3. **The blocks for a frame's vertices** begin with 8 MB and grow to 32 MB where a frame fills one or a single draw
   needs half of one.
4. **Four threads load shaders** from the driver's cache at the start. When one shader takes a second, or a dozen take a
   quarter of a second on average, the driver is compiling, as after an update of it: then all threads join
   (`dxvk.fewCompilersWhenFast`).

## Consequences

On the same map after two minutes, together with [0635](0635-what-a-path-traced-session-does-not-hold.md) (GiB, five
launches of each package):

| | Published package | Now |
|---|---:|---:|
| 4K, the renderer's and the driver's system memory for the card | 1.36 to 1.38 | 0.51 to 0.52 |
| 4K, RAM of the game | 4.0 to 4.3 | 2.8 to 2.9 |
| 4K, committed memory of the game | 8.3 to 8.6 | 6.7 to 6.9 |
| 1080p, RAM of the game | 3.9 to 4.1 | 2.7 to 2.8 |
| 1080p, committed memory of the game | 6.6 to 6.9 | 5.2 to 5.3 |
