# 0643. The order of a switch and its limits

- **Status** Accepted 2026-12-28, PR #64 review.
- **Scope** The companion's [controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua.md)
  and its [menu script](../../companion/nativeloader/lua/nativeloader/menu/renderer.lua.md), package only.
- **Changes** [0597](0597-in-game-renderer-switch.md) (the poll in every session),
  [0628](0628-source-switch-recovery.md) (which map remasters take part) and [0629](0629-map-renderer-and-profiles.md)
  (who sets MSAA).
- **Goes with** [0633](0633-lua-material-values-survive-a-switch.md) and
  [0640](0640-rtx-does-not-depend-on-the-switch.md).

## Context

Each switch now makes the engine read every material again and stops the game for a few seconds. The first controller
was written for a switch that costs nothing.

- With anti-aliasing (MSAA) on it waited for a sample count that it could not change: Garry's Mod refuses
  `mat_antialias` to client Lua. The switch did nothing, Source could not be left, and RTX logged three errors a second.
- Only two of the project's map remasters got their textures back. A map started in Source stayed without the settings
  of its remaster for good.
- Any server can run `nativeloader_rtx` on a player's computer and make the game stand still.
- A guest of a host with this package ran two controllers. Each took the other's settings of Source for the player's.

## Decision

1. **One order, told to every script.** `NativeLoaderRasterActive` is true from the first frame that Source presents,
   and from the start of a map that begins in Source. Then `NativeLoaderRendererChanged(false)`, the reload, the values
   of 0633, and in the next `Think` `NativeLoaderShaderChanged(true)`. Back: shadows off, the reload, the values,
   `NativeLoaderShaderChanged(false)`, the settings, `NativeLoaderRendererChanged(true)`. A fifth of a second later,
   when the console has run those settings, path tracing is asked for. The shader event follows every reload, also when
   the player clicks while the game stands still. A return that has begun is finished first.
2. **Nothing runs from frame to frame with RTX on.** A change of the setting wakes the controller, and one look a second
   takes back a Source view that nobody asked it for.
3. **A map remaster is known by a name:** a `PreRender` hook `<NAME>RTX_EngineSettings` that belongs to the global
   `<NAME>RTX`. For the visit it is put into its stock mode, its settings timers pause, the map's glow sprites show, and
   what it draws for Remix is taken out. After the return the functions of its own start run again, those it has. A
   visit waits for a remaster that is about to start.
4. **On another player's server** a further switch waits until the last one has been complete for 20 seconds, and the
   panel counts down. One that never completes holds the next one back for 20 seconds from its beginning. The first is
   never held back. Single-player and one's own listen server have no pause.
5. **The menu sets what client Lua may not.** It turns MSAA off when RTX is chosen or a Source frame used DLSS, FSR or a
   frame generator, and never on again. It gives Source four lights on a model where the session has fewer. No switch
   waits for either.
6. **A second copy of the controller stands aside** ([0584](0584-a-guest-fetches-the-characters-that-stand-there.md)).
   The flags are then in the game's own global table, where the RTX fixes and the render guard read them.
7. **A choice that still waits holds for the next map.**

## Alternatives considered

- **Letting a return to RTX through at once on a server:** a server that asks every second then causes 42 reloads in ten
  minutes instead of 25.
- **Refusing servers altogether:** they can run any client command of a player's own. The first switch stays possible.

## Consequences

- The author of a remaster has to do nothing but keep the hook's name. In a simulation of the 25 remasters that have it,
  with their own Lua, 100 of 100 runs ended like a start with RTX. Site 19 RTX has no such hook and keeps its visibility
  settings in Source.
- When MSAA is on first and an upscaler is chosen for Source afterwards, no frame ever uses it, so the menu does not
  act. The panel says what to do.
- For 0.2 seconds before path tracing resumes the screen shows the map without RTX's additions.

Tested without the game: the real controller in a stand-in of the game's frames, with random clicks and freezes from
0.05 to 25 seconds (96 runs). The order of the events in the game itself was read in the public build's libraries.
