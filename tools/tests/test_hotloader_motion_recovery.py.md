# test_hotloader_motion_recovery.py

Runs the [movement recovery scenes](hotloader_motion_recovery.lua.md) under LuaJIT, with one fresh
interpreter for each scene. It inserts those scenes just before the dispatch point of the original
[Life harness](hotloader_life_harness.lua.md) in memory. Production files load from the Model Hotloader
tree through that harness.

Run as part of [the test gate](../test.ps1.md), or alone from the repository root.

```powershell
python -I -B tools\lib\hidden_desktop.py --require -- python -I -B tools\tests\test_hotloader_motion_recovery.py -v
```

The test reads the harness, its native stub, the scenario file and the production Lua modules. It
reports the affected scenario and the LuaJIT output on a failure. No game files or settings change.
Exit 0 means all tests passed or the interpreter was unavailable and reported as skipped. A failed
check or unreadable input gives a nonzero exit.

The contact checks use the same event reader as the game. Delayed state is simulated
by advancing the harness clock before supplying each networked field.

Twenty nearby observers receive repeated hits through the server's damage
callback. Check turns, cooldowns, line of sight, pose and awareness. A second
case fills one, four or six motors and changes the current aiming target.
Both scenarios use the existing stand-ins and write no extra files.

The `trim_focus` scenario changes the target between six active contacts
and a reduction of either budget to one. It checks all six positions and
verifies the aim query stops when there is no further contention.

`motion_return_glance` overlaps two legal gaze deadlines and checks both
the resulting networked target and the timing of acknowledgement. The same
fixture covers manual gaze and a removed companion. It retains the original
pair test and its bounds.
