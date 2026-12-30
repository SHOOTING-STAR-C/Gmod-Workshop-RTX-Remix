# map_reload_harness.lua

The LuaJIT harness of [`test_map_reload.py`](test_map_reload.py.md): the shipped
[`!nativeloader_map_reload.lua`](../../companion/nativeloader/lua/autorun/!nativeloader_map_reload.lua.md) beside a map pack
written like the published ones, with GMod's hooks, console commands and spawn menu bar stood in.

- **`single...`, `own_server...`, `source`, `rtx_off`:** the game runs all add-ons' autoruns by name, builds the menu bar and
  calls `InitPostEntity`.
- **`remote...`:** the real `loader/client/bootstrap.lua` runs the files as verified packages, with the hook settings that the
  client module gives it. `..._folder` is a pack whose own folder registers the command, `..._late` one that registers in
  `InitPostEntity`.
- **`guest...`:** the same after a server that sent files of its own: the package and the pack (`guest`), or the pack alone, to
  a player without it (`guest_of_a_pack`) and with it (`guest_with_the_pack`). Rebuilding the bar during a reload
  must keep the same deadline and the guest's own callback.
- `remote_unrelated` checks that a verified tool with a similar command and a pack's separate settings action
  keep their original callbacks. Neither adds a reload entry.
- `own_server_again` registers replacement callbacks immediately and on the next frame, then raises an error.
  The other pack must still reload and the latest callback must be available on the next click.
- `own_server_bar` supplies a replacement menu bar before it becomes the global one and tests a function with
  no source information. The `*_paths` cases use a hyphenated client autorun and a nested pack script.
- **The anti-cheat** is a stand-in for Nova Defender 1.12.0: it replaces `concommand.Add` with a function that notes each
  name, and looks through `concommand.GetTable`.

```powershell
luajit tools\tests\map_reload_harness.lua "companion\nativeloader\lua\autorun\!nativeloader_map_reload.lua" loader\client\bootstrap.lua <scenario> [name,name,...]
```

The names are for `remote_names` only: one pack that registers each of them. **Output:** `PASS <scenario>`; an error and a
non-zero exit otherwise. **Writes:** nothing.
