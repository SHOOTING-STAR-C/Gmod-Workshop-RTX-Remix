# renderer_switch_harness.lua

The reload scenarios cover both orders of a click and a renderer change. In `remaster-guest` the host's controller
reads the guest menu's deadline, and a click after a request for Source has no effect. In `remaster-reload-gap` the
pack removes its PreRender hook during the restart. The controller must wait even during that gap.

In `remaster-guest-pack`, the guest also has the subscribed pack. Its private hook replaces the
callback on the shared map table. Both guest scenarios check the pause and exactly one resume,
including the wait between multiplayer renderer switches.

The mocked game behind [test_renderer_switch.py](test_renderer_switch.py.md). It runs the real
[renderer controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua.md) and plays one scenario.

```powershell
luajit tools\tests\renderer_switch_harness.lua <controller.lua> <scenario>
luajit tools\tests\renderer_switch_harness.lua <controller.lua> probe <probe of tools\qa> [<fault>]
```

It prints `PASS <scenario>` and exits 0, or raises a Lua error. No game, network or files.

## What the game does here

- **A frame** has the order of the game's: the player's click, the console, the timers, `Think`, then the picture. That one
  begins with the reload of the materials if one is due, then come `PreRender`, `PreDrawTranslucentRenderables` and
  `PostRender`. A frame of a menu alone has the reload and none of the hooks.
- **The console** runs a command on the next frame, and refuses the picture's names that Garry's Mod refuses to client Lua
  (from the 332-name list in its `client.dll`, the same in the public, dev and x86-64 builds): `mat_antialias`,
  `mat_aaquality`, `r_waterforceexpensive` and others raise an error. So does a write to a setting whose change makes the
  game read all its materials once more (`mat_specular`, `r_flashlightdepthtexture` and three others).
- **The renderer and the materials** answer when a frame is presented, not when they are asked. A material reload takes six
  seconds of real time and none of the game's, and drops everything Lua had written on a material. The runtime's own state
  outlives a map.
- **Rasterised frames with path tracing's materials** are not shown by the runtime for ten seconds of a visit. More than
  ten of them in a row (half a second) are an error, or forty when someone clicks all the time.
- **The render guard** writes those values again when it is told to (its script has [tests of its
  own](test_material_writes.py.md)). A picture without them is an error, and so are a replay for the wrong renderer, one
  without a reload and one while the map closes.
- **Hooks** are walked as the game walks them. Adding one to an event that is running is an error.
- **Timers** count game time. `timer.Pause` may not say that it worked.
- **Shadows** that come within 0.55 seconds or four frames of a change of the visibility or the materials are an error: that
  can end the game.
- **After every return** the settings must be exactly what they were, and nothing of the controller may run from frame to
  frame.

## Scenarios

| Scenario | Checks |
|---|---|
| `vanilla`, `old` | nothing registered in a start without RTX, or with a module without the switch |
| `idle` | ten minutes of RTX: no poll, nothing sent, one look a second; a Source view that other Lua asked for is taken back; a key pressed in another `Think` hook still switches |
| `normal`, `own`, `rapid`, `queued`, `shutdown`, `busy` | both directions with fixed materials, the raster picture announced before the second frame of it, a player's own settings, fast clicks, a stalled renderer, leaving, a poster, VR |
| `sm3`, `reversed`, `reenter`, `turnaround`, `dx9`, `leaving`, `new-game` | both directions with Source's shaders: the frame before the reload, reversals before and after each acknowledgement, a first 3.0 pair that comes late, leaving, a map from the New Game screen where cheat variables cannot change |
| `timings` | 4,368 schedules of three clicks at seven presentation rates, each of which must settle |
| `writes`, `writes-older`, `writes-error` | Lua values return on the first picture after reload. A missing replay does not block the switch. Each failed pass is reported once. No writes occur while closing the map. |
| `server-mirror`, `server-unmodified` | The guest reports only actual view changes to a host that offers the mirror channel. No message is sent during the cooldown or without the channel. |
| `probe` with `stale` | The values survived but the controller still sees the report from the preceding switch. The real game probe must fail. |
| `freeze-click` | a click while the game stands still, which comes with the first frame after it: every reload is told of, at once |
| `covered` | the reload comes with frames that show a menu alone |
| `taken` | other Lua takes Source's materials away: the flags follow, and they are asked for again |
| `card`, `card-other`, `card-none` | Source draws the map's depth first on an NVIDIA card only, not on another one or without a report of the loader |
| `msaa` | either direction goes ahead with MSAA on, and `msaa()` tells when it keeps Source's upscaler or generator from working |
| `profiles` | the three Source settings go to the runtime together, once for each change |
| `launch`, `launch-cancel`, `map`, `next-map` | a map started in Source, RTX chosen before it was handed over, a module that cannot start in Source, the choice over a change of the map |
| `copy`, `copy-alone` | a guest whose package runs a second time through the real `loader/client/bootstrap.lua`: one controller, flags that both copies read, each script told once; and a server without the package |
| `server`, `server-host`, `server-launch` | the 20 seconds between switches, what the panel is told, a server that toggles every second; no pause for a host, nor for the first change |
| `server-stuck`, `server-leave` | a switch that never comes to its end leaves the way back open after 20 seconds; a choice that waits when the map changes holds for the next one |
| `agency*`, `tags*` | the hand-over to two remasters: stock mode, a paused, expired or foreign timer, a replaced owner, a changed flag, an error |
| `remaster*` | a remaster of each kind after an RTX start, after a switch just before its own start or in the middle of a reload from the spawn menu, and after a Source start; `remaster-guest` is that reload by a guest of a host with the package and the pack, where the host's controller is in charge. In Source its mirrors are gone, its glow sprites show and none of its values stands on a material. Before the first traced picture its textures, hidden materials, settings and own sun are as after an untouched start, and the RTX fixes' textures do not stay over its own. One that never starts holds nobody up. After a Source start and just before its own the load accelerator's function stands in the place of its callback |
| `probe` | a probe of `tools/qa` beside the controller, in a game that does everything right or with one fault: `water` (the water does not hand over), `setting` (one is not restored), `materials` (Source keeps the fixed shaders), `dx9` (no 3.0 pair), `msaa` (MSAA stays on), `support` (RTX says it has shaders), `writes` (what Lua wrote on a material is lost) |
