# sv_remove_entities.lua

Server autorun for the RTX fixes. At player join, mirror creation and a local renderer change,
the host's transmission filter keeps `func_reflective_glass` dormant for tracing and restores it
for Source reflections. It preserves the original entity, map inputs and other players' visibility.
It reads the server module's renderer status and writes no files. There is no process exit code.
