# 0639. Two frames may wait for the GPU while Reflex is on

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** Runtime patch ([runtime/README.md](../../runtime/README.md)).

## Context

At 1920x1080 long and short frames took turns, 6.4 and 8.7 ms, for seconds on end. The 99th percentile of the frame
times (11.2 ms at a mean of 7.9 ms) came from this rhythm and not from single slow frames.

The package allows one frame to wait (`d3d9.maxFrameLatency = 1`, from the classic install). So the game begins frame N
when the GPU has finished frame N - 2. Let the processor need C ms from there until the GPU has the frame, and the GPU G
ms for a frame. With C below G, as at 4K, the GPU always has work. With C above G it runs dry before every frame, frame
N ends C + G after frame N - 2, and nothing pulls the frames between them into the middle: they alternate between any
two lengths that sum up to C + G, for as long as nothing disturbs them.

## Decision

While Reflex is on, which is the default on NVIDIA cards, two frames may wait. That is what the renderer does without
the option. Reflex delays the start of a frame by itself, only as far as the GPU is behind, so the queue does not get
longer where the GPU limits the frame rate. Without Reflex, and in VR, which paces its frames itself, the cap of one
stays.

## Consequences

Alternated within one launch at 1920x1080 (gm_csgoagency, an RTX 5090, eight seconds each time):

| | Frames a second | 99th percentile | Card busy |
|---|---|---|---|
| One frame may wait | 121.4, 121.3, 119.9 | 33.3, 33.5, 33.3 ms | 65 to 66 % |
| Two may wait | 141.5, 141.4, 141.6 | 9.9, 9.5, 9.6 ms | 76 % |

Another program used about a fifth of the card meanwhile. On a quiet card the same launch had 147 to 151 frames a second
with two and 138 to 143 with one. At 4K, where the card sets the pace, nothing changes.

`rtx.reflexSecondFrame` turns it off. A first comparison said that it brings nothing: the game had refused each change
back, so one was compared with one. The rig says so now.
