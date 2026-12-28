# hotloader_settings_recovery.lua

Exercises the production Life, EEER and body sound adapters under LuaJIT. Each simulated map opens a new realm. The file API copies tables on read and write and rejects writes outside the Life data directory. The engine objects and list of available voices are stand-ins. Both menus exercise all nine nonverbal preview choices, separate stock speech and pain modes, and the enemy composure setting. The voice lookup, saved choices, convars, menus and delayed air events are the add-on's Lua.

Run [the Python driver](test_hotloader_settings_recovery.py.md), or use the hidden desktop launcher with `luajit tools/tests/hotloader_settings_recovery.lua <lua/mmdhl> <case>`. The driver's test methods list all cases. The files under `<lua/mmdhl>` are read only. The harness uses synthetic paths and in-memory settings, needs no GMod install and changes no game or add-on files. Exit 0 with `PASS <case>` on success. Any mismatch raises an error with the failed condition.

Additional cases exercise rejected and partial saves, reload after failure, targeted warnings, one-time transfers, and duplicate choices. The simulated filesystem stores test data only in memory.

The settings page also checks the four quiet player reaction modes, including editing them as a guest and opening a fresh client realm after each value.

A continuous slider case checks the first edit, final value, cleanup, shutdown, hot reload and immediate discrete changes in both realms.

The simulated server records the body sound channel when NPC and corpse
membership changes. It checks the original availability flag followed by both
ownership flags and the unaffected group, in addition to save and reload.
