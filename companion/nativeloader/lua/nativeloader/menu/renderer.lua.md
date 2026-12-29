# menu/renderer.lua

Menu realm script of an RTX start, run by the RTX client module. It does what only the menu can: choose the renderer of the
next map, turn MSAA off, give Source its lights on models, and say when RTX Remix needs a restart. It writes no file, setting
or cookie and has no exit code.

## The Map renderer panel

On the home page, beside the loader's diagnostics, a panel offers **RTX Remix** and **Vanilla (Source)** for the next map.
The choice belongs to this game process, as the one in the RTX Remix tab ([the controller](../../autorun/client/nativeloader_renderer.lua.md))
does: every new start is RTX. The panel does not start a map; the game's own menu does.

- **It needs** the engine guard's menu-only `LaunchRTXV1`. It stays away when `SourceStateV1` gives another state than
  `switchable`: `fixed` means that this start has no Source shaders.
- **RTX Remix needs one restart.** With the state `refused` the same panel says so instead, without the two buttons. After an
  update of Garry's Mod the guard did not recognise the game's shader code, so this start shows Source's own picture. The
  guard has noted it, and the next start is made without Source shaders and traces again.
- **Two close buttons**, one on this panel and one on the diagnostics (it works with loader 1.1.1 too). Each hides its panel
  until the next game start, also when the page is loaded again.
- **Its place.** Beside or above the diagnostics, wherever neither they, the news, the loader's update notice, the notice about
  the x86-64 branch nor the menu's links are in the way; narrower on a small screen. Where no such place is left it covers
  the game's news, never a notice.

The page asks for `Choose(true|false)`, `Hide(true|false)` and `Install()` only. Calls while a map loads or runs are ignored.

## MSAA

RTX uses single-sample targets by policy. Source reconstruction and frame generation require them.
Garry's Mod refuses `mat_antialias` and
`mat_aaquality` to client Lua, but not to the menu. So this script sets both to 0 when

- RTX Remix is the chosen renderer, or
- the Source profile requests DLSS, FSR or a frame generator, including an effective Follow RTX choice.

It does so when the menu opens, when RTX Remix is chosen on the home page, and within a second of any later change, in a map
too, but not while a map loads. Each change is answered once. When the game does not follow, it asks three times and then says
so on the console. MSAA is never set back; the player's own video setting is not touched, for only `mat_savechanges` writes
it. In Source with the upscaler and the generator off the player's MSAA stays. Bit 8 in `RasterReadV1` reports the
request before the first compatible frame. The submission bits still work with an older runtime. Changing the sample
count or disabling the requirement starts a new attempt window.

## Lights on models

Source lights a model with up to four of the map's lights (`r_worldlights`). A session that starts with fewer, because a
traced picture does not need them, gets four while Source is on the screen and its own number again with RTX Remix, each
within a second. Garry's Mod refuses this name to client Lua too. A number that the player types during the visit stays.
The package starts with two (the RTX fixes' `autoexec.cfg`). Where the number is four from the start, nothing is sent and the
runtime is not asked.

## Cost

One timer, once a second: the two MSAA values and the lights, and on the home page the placement of the panel. In a game
nothing goes to the page, and the page has no timer of its own.

[Tests](../../../../../tools/tests/test_renderer_switch.py.md): the script in a mocked menu, and the panel's place on the home
page.
