# renderer_menu_page.js

The page's half of the Map renderer panel, for [test_renderer_switch.py](test_renderer_switch.py.md): the `PAGE` string of
[`nativeloader/menu/renderer.lua`](../../companion/nativeloader/lua/nativeloader/menu/renderer.lua.md) in Node.js, against a
home page of boxes. Their sizes are those of the game's own page in a browser.

```powershell
node tools\tests\renderer_menu_page.js companion\nativeloader\lua\nativeloader\menu\renderer.lua
```

- `place`: at six screen sizes from 1280 x 720 to 3840 x 2160, with the loader's update notice, the wide x86-64 notice or
  neither, and with or without the diagnostics, the panel covers none of them, nor the news or the menu's links, and lies in
  the window.
- `moves`: it makes room for a notice that comes later and goes back after it.
- `links`: longer menu entries stay free.
- `crowded`: where there is no free place it covers the news, over the notices rather than under them.
- `buttons`: the four calls the page can make, and the choice it shows.
- `home`: hidden on other pages, over a game, after leaving the menu, when closed and without a choice.
- `restart`: the restart notice is the same panel without the two buttons, and a page never gets two.

A timer on the page is an error. Prints `PASS <case>` lines and exits 0; prints `FAIL <what>` and exits 1 otherwise. Reads one
file and writes none.
