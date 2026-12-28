# test_sounds.py

The RTX package's sounds (part [`sounds`](../../packages/sounds/README.md)): that the add-on's tables name only clips that lie in the archives
([`clips.json`](../sound/build_sounds.py.md) says which), that each of the 40 voices answers each moment with enough takes, that the names other parts
call exist, what is chosen and played ([sounds_harness.lua](sounds_harness.lua.md)), that the encoder gives back what it was given, what the builder
puts where and refuses, that the packager takes only the archives described, and that no recording lies in the repository.

```powershell
python -E -s tools/tests/test_sounds.py
```

Builder fixtures retain the input master folder `v/` and verify that voice paths in
the archives start with `nlsounds/v2/`. The [voice tests](voice_recovery.lua.md) verify
fallback to the game when only an earlier release is mounted.

The moment list includes voiced exertion (`winded`), independently of the existing unvoiced
`tired` rows. [Runtime tests](voice_recovery.lua.md) verify the settings and selection behavior.

It needs no archives: the tables are compared with `clips.json`. Temporary files only. Exit codes as `unittest`. Parts are skipped without LuaJIT.
