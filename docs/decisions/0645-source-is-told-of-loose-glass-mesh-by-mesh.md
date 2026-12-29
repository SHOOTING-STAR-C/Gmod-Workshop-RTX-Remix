# 0645. Source is told of loose glass mesh by mesh, and lights it by its place

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** The [glass module](../../glass/native/README.md#source-display) and the glass add-on's Lua, package only.
- **Replaces** decision 2 of [0632](0632-source-simulation-draws.md).
- **Goes with** [0567](0567-what-is-left-in-a-frame-is-loose-glass.md) and [0568](0568-loose-glass-gives-way.md).

## Context

For Source the native world handed over all loose glass in one copy, and Lua made it into meshes that belonged to the
place of the eye. In the test rig (below) that had these costs:

- With one splinter on a table every frame copied everything again, also when nothing moved: 5.9 to 7.5 ms a frame
  beside 11,024 dice. Each 64 units of a walk made the whole floor anew.
- A clock that limits the uploads ran ahead of the time meanwhile. The next pane that broke was then not shown until all
  of it lay still.
- Plates past 9,600 triangles were left out in the order the panes had broken, not by distance.
- All of it was unlit. Cracks, dice and frosted windows glowed in dark rooms.

## Decision

1. **What lies is told once.** A square of floor, or what lies on a thing, is one mesh, bound to the floor or the thing
   and not to the eye. New dice are a further layer. A counter of changes says whether there is anything to ask, so
   glass at rest asks nothing. A lift that moves costs a new place and no new mesh.
2. **What moves is told with each picture** and always has the same share, 600 sides of dice, the nearest first. A die
   that is seen is not pushed out by others, and one that comes to rest stays among them until its square's mesh is
   complete.
3. **Limits are in what is uploaded, not in what exists:** about 4,000 corners in a sixtieth of a second, and 0.9 to 2
   ms of Lua a picture. While plates of a falling pane wait it may be two and a half times as much, because a late plate
   is a hole. The next plan is worked out on the physics thread.
4. **Plates hang in bundles** of those that let go at about the same time. Each gets its own mesh shortly before it
   goes, and after that only its place is sent. The nearest pane comes first.
5. **A die has three of its six sides,** the first at once and the other two when there is time, instead of the one that
   is seen best.
6. **Glass is lit by its place.** The materials are lit as the game lights its models. The engine works out six colours
   for a place of 32 units, for at most 0.3 ms a picture. What moves has a light of its own that follows without a jump.
   Near glass is drawn once more for each flashlight, four at most.
7. **RTX has none of this.** The path tracer's lists and its materials stay as they were.

## Alternatives considered

- **Colouring the unlit meshes with `render.SetColorModulation`:** the game's mesh draws do not read it.
- **Places of 256 or 64 units for the light:** at the 77 of 239 breakable windows of the installed maps where the light
  differs most, one light for a place is more than three times off at 17 % of the spots with 256 units, 1.9 % with 64
  and 0.7 % with 32.

## Consequences

Measured in a rig with the real module, the add-on's own Lua and a stand-in for the game's meshes, at 144 frames a
second on a computer where games were running. The times are noisy, the counts are exact:

| The glass hook's time in a frame | Before | Now |
|---|---:|---:|
| A pane of 128 x 128 falls beside a table, mean / worst | 3.1 to 3.9 / 12.7 to 17.1 ms | 0.13 to 0.17 / 0.8 to 1.1 ms |
| At rest, 11,024 dice, 105 of them on the table | 5.9 to 7.5 ms | 0.006 ms |
| Six panes at once, mean / worst | 8.7 to 10.7 / 40 to 49 ms | 0.31 to 0.40 / 1.3 to 1.9 ms |
| Most corners uploaded in a frame, one pane | 44,096 | 4,040 |

- Settled glass is more draws: 110 to 160 meshes for the 11,000 dice of one pane instead of about 8, and more video
  memory (about 8 MB instead of 4.5 for 21,700 dice, computed). That is the price of not making the floor anew.
- With four panes at once thousands of dice are on the floor before there is time to tell of them. They appear over
  about a second.
- Limits kept on purpose: broken plate edges within 420 units, single flying dice within 2,000, four flashlights.
- In RTX the lists of two falling panes are bit for bit those of before the pull request.

**In the game** (one run on gm_construct, public build, 29 December, on a busy computer): a tempered and an annealed
pane break, fall and stay, and at rest no mesh is made again. A small mesh costs 0.06 to 0.10 ms. 477 to 627 draws of
settled glass cost 0.25 to 0.5 ms of Lua a frame. Five panes and a rocket: the worst frame took 26 ms at a mean of 5.3.
After RTX and back the same pieces lie there. Not looked at yet: glass in the dark, in a flashlight and on things that
move.
