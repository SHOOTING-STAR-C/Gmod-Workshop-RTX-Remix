# suite_trace.lua

[`check.py`](../check.py.md) sets `LUA_INIT` to this file, so every LuaJIT process of a test runs it first. It appends the name of each file
the process opens for reading (`io.open`, `io.lines`, `io.input`, `loadfile`, `dofile`, `require`) to the file `NL_TRACE_FILES` names.
Without that variable it does nothing. Results, errors and stack levels stay as they are.
