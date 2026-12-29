# sv_remove_entities.lua

Server script of the RTX fixes. A mirror (`func_reflective_glass`, one in gm_construct) makes the game draw the whole
scene a second time, which takes the world out of a path traced picture. The entity stays on the map with its inputs,
but it is not sent to the players:

- Another player never gets it, because the server cannot know which renderer that computer uses. On a server with this
  package a guest therefore sees the wall behind the mirror in Source too. The mirror stays solid.
- The local player gets it only while Source draws, because Source's reflections need it.

A map without a mirror adds nothing that runs each tick. With one, the script compares the server module's renderer
(`nlengineguard.SourceShadersV1`) every tick and sets the filter again only when that has changed. A dedicated server has
no renderer and never sends the mirror. No files, no exit code. Test: `tools/tests/test_fixes_switch.py` (`mirrors`).
