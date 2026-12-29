# renderer_menu_harness.lua

Runs the companion's menu script
[`nativeloader/menu/renderer.lua`](../../companion/nativeloader/lua/nativeloader/menu/renderer.lua.md) in a mocked menu realm
for [test_renderer_switch.py](test_renderer_switch.py.md).

```powershell
luajit tools\tests\renderer_menu_harness.lua <renderer.lua> <scenario>
```

| Scenario | Checks |
|---|---|
| `client` | nothing outside the menu realm |
| `choice` | the panel's state and texts; the page is built once and only placed again after that; only a boolean chooses; both close buttons hold until the next start; nothing is taken while a map loads or runs |
| `game` | leaving the menu hides the panel, ten minutes in a game send nothing to the page and do not ask the runtime, and the panel comes back |
| `old` | a package without the switch, and one that knows only the choice |
| `state` | `fixed` and `refused` offer no renderer, and `refused` alone asks for the restart |
| `msaa` | with RTX chosen both values go to zero before a map can load, once for each time they are set, in a map too, not while one loads |
| `source` | Manual MSAA survives plain Source. A requested temporal profile resets it even before its first submission. Old submission flags and switching to RTX also reset it. |
| `lights` | a session with two lights a model has four while Source is on the screen, once a visit, and its own number after it; what the player types meanwhile stays; a game that refuses is asked once |
| `refused`, `lost` | three attempts, one line on the console, and a new change starts anew |

The mocks: the page as a list of calls, one timer, the runtime's status word, the guard's functions, and a console that
follows at once, refuses with an error or loses the command. Any command but the two of MSAA with `0`, and in `lights` the
number of lights, is an error. Prints `PASS <scenario>` and exits 0, or raises a Lua error. Writes nothing.
