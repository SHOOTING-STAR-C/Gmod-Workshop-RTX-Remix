# test_material_writes.py

Tests [`_nativeloader_material_writes.lua`](../../companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua.md),
which writes Lua's material values again after a renderer switch. Each case runs the real script in LuaJIT beside small
stand-ins for materials that lose their values on a reload, as the game's do.

Regression cases clear an integer flag before a reload with 120 other materials, mix edits to separate bits, and
fail a read during replay. Paths containing words such as `remix` or `rtx` in another add-on must keep their values.

Checked: other add-ons' values in both renderers; one vector used for many materials; values of files made for path tracing
only with RTX, and the older value in Source; the solid colour fixer left to its own pass; the order of the writes, and the
setters without a key; that of `$flags` only the bits come back that Lua changed; that a write that fails does not stop the
others; that a repeated write makes no garbage; that nothing is installed where no switch is possible or RTX is off.

    python -m unittest discover -s tools/tests -p test_material_writes.py -v

No game is needed. Without LuaJIT the cases are skipped. Exit 0 on success; it writes nothing.
