# test_check.py

Tests [`check.py`](../check.py.md) and its parts in `lib` with small made-up repositories in `out\tmp`: a pass counts until something the test
read changes (also through a started program and through LuaJIT), before and after the commit; a failure is reported and not remembered; what
changes during a run is not remembered; every test is in exactly one part when a file is cut; a test that never started is reported; the
number of jobs beside a person; the sources of a native test from made-up Ninja records; a damaged file of passes.

```powershell
tools\check.ps1 --only test_check
```

About 12 seconds on one processor. Needs git; one test is skipped without LuaJIT.
