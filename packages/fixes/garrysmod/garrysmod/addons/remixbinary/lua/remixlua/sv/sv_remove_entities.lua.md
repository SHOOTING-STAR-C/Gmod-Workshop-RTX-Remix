# sv_remove_entities.lua

Server script of the RTX fixes. A mirror (`func_reflective_glass`, one in gm_construct) makes the game draw the whole
scene a second time, which takes the world out of a path traced picture. The entity stays on the map with its inputs,
and the filter is per player.

- A guest gets the game's normal mirror until their own client reports path tracing. The one-bit
  `nl_mirror_view_v1` message applies to the sender alone. Source restores the mirror, also after a map clean-up.
  A guest with an unmodified game needs no script or setting.
- The local player gets it only while Source draws, because Source's reflections need it.

A map without a mirror adds nothing that runs each tick. With one, the script compares the server module's renderer
(`nlengineguard.SourceShadersV1`) every tick and sets the filter again only when that has changed. A dedicated server has
no renderer and uses the guests' reports alone. No files or process exit code. Tested by
`tools/tests/test_fixes_switch.py` (`mirrors`).
