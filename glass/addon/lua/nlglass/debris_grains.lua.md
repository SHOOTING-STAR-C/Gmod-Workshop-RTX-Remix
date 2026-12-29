# debris_grains.lua

Loose glass that gives way (ADR 0568), client only, included by [`debris.lua`](debris.lua.md). The finest of what breaks (dice, splinters, flakes,
powder) are grains of the [native world](../../../native/README.md): they fall, bounce, roll and come to rest there, on the thread of the
physics; feet, crates, bodies, doors, bullets and blasts push them aside and they lie where they came to rest; the path tracer is given their meshes
directly. While Source draws the world the meshes are made here, from the same grains and plates.

- `Open(api)`: once, when the native world is there. `on` stays false, with `reason`, where the glass module or the renderer is an older one or
  the path tracer does not run: then [`debris_crumbs.lua`](debris_crumbs.lua.md) does all of it as before.
- `Put(x, y, z, vx, vy, vz, size, flake, look, longer, gone)`: one grain more, handed over with the next step; at most 2,048 between two.
- `Hand(eye, life, amount)`: before a step: the new ones, and from where, for how long and how many of them are looked at (22,000 lie at most,
  by the setting for crumbs).
- `Read(owner)`: after a step: whether they want another one (none is asked for once all of them lie), and what was heard: a foot that kicks
  some (at most four times a second a foot), something that ploughs through them (a loop on that entity, by dice a second), a spray where a bullet or a blast
  went in. `owner(key)` names the entity behind a number of `debris_scene.lua`.
- `Feet(entity, dt, add)`: the soles of whoever walks near glass, as two small boxes under the foot bones; two that take turns under the body where a
  model has no such bones. Asked by [`debris_scene.lua`](debris_scene.lua.md) for players and NPCs near glass only. Whoever looks through their own eyes has those two as well: setting their bones up for it would cost more than all the rest.
- `Due()`: every three seconds, while some lie: how long it is since the last time. The step taken for it is told that time, or nothing that lies at rest would ever grow old; else `false`.
- `Under(who)`: whether somebody has just walked in them. `Lies`, `Waiting`, `Share`, `Clear`.

**In Source** ([ADR 0632](../../../../docs/decisions/0632-source-simulation-draws.md)). `view` holds all that is kept for it; while the path tracer draws it is `nil`, and none of this is asked, made or kept.

- `Turn(on)`: Source begins to draw the world, or ends: then every mesh goes and the native world lets go of its view. Called by [`look.lua`](look.lua.md), whose `Pass` runs in the hook
  `NativeLoaderShaderChanged` too.
- `Tell()`: once a picture, between two steps. Asks whether something has changed; only then takes [one mesh after the other](../../../native/README.md#source-display) and makes it.
  At most 4,000 corners (`VERTICES`) in a sixtieth of a second and in a picture, and at most 9 % of a picture's time (`SHARE`, from 0.9 to 2 ms) once what moves is there; two and a half times that
  (`PLATES`) while plates of a sheet are told, for one that comes too late is a hole. What there was no room for comes with the next picture. A square's mesh takes the place of the old one only
  when all of it is made.
- What moves has the same part of every picture (`MOVES`, 0.6): with more of it in every other one hundreds of dice went on and off as they fell. It comes in up to four meshes, of one moment, and
  they are always taken over together.
- A mesh that cannot be begun (another add-on has left one of its own open): what was told is kept for a second and tried again, and what is drawn stays.
- `DrawSource(view, torch)`: the dice, which hide what is behind them, then the webs of the plates and their edges, each in the light of its place, which is looked for again when it has moved;
  `torch`: once more, for a flashlight. Answers how many draws.
- `SourceStats(out)` for `NLGlassDebris.Stats()`: `source_faces` quads in meshes now; since Source draws the world `source_told` quads and `source_meshes` meshes made, `source_ms` the last
  picture's time, `source_sum_ms` all of it, `source_peak_ms` the longest, `source_most` the most corners in a share. Divide the sum by the meshes for what one costs.

Client setting `rtx_glass_give` (percent, 100; 0 to 200): how readily they give way. 0: they lie still, and no feet are looked for.

No files, no network. Tested by `tools/tests/glass_debris_harness.lua` (modes `grains` and `source`) with a module that answers as the native one does, and by
`glass/native/tests/test_grains.cpp` and `test_source_view.cpp`.
