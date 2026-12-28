# test_hotloader_face_recovery.py

Runs the [client scenarios](hotloader_face_recovery.lua.md) with the checkout’s Lua sources.
Run `tools/test.ps1` or `python tools/lib/hidden_desktop.py -- python -B -m unittest tools.tests.test_hotloader_face_recovery` from the repository root.

The scenarios include a quick off/on during native release. Requires Python and LuaJIT. Without LuaJIT it reports skipped tests. It launches no game, uses
no player files and writes no settings. The test runner prints the scenario results. It exits
zero on success and nonzero on a failed assertion, crash or timeout.

The underwater bubble check exercises the engine fallback when RTX Water is absent or declines to draw. When it draws the effect, the fallback remains idle.

The mouth editor distinguishes Automatic, Off and an explicit shape for each slot. Only inherited choices accepted by the native writer carry an EEER label. Reset clears the per-model overrides. Opening a list populates only that list.

The `versions` scenario moves a real client controller through stage three and
back with numeric and text versions, missing or broken functions and a late
version 5 bridge. The `partial` scenario verifies that a profile-only client
keeps its styles and offers no editor without a callable mouth mapper.
