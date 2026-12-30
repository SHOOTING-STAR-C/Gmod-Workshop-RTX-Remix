# 0720 One command runs what a branch can break, and no pass is repeated

Status: proposed 2026-12-30.

## Why

The user: "Most of the time (40%) of our work actually just on running test, 40% on building package, only 20% is actually doing work. [...]
I had noticed a pattern of repeating running long tests we have." The Python suite has 4,031 tests in 314 files and takes 1,410 seconds of
processor time. 70 starts of the C++ compiler through PowerShell took 665 of them, most of it in `vcvars64.bat`, 4,432 starts of LuaJIT 301.
Every worktree ran all of it again for a change of one Lua file, and twelve jobs at normal priority left the user no processor for the game.

## Decision

1. `tools\check.ps1` is the check for a pull request. It picks what a branch's files can break from what each test read in its last run, not
   from a list somebody has to keep.
2. A pass is remembered by the content of what the test read and by the tools, in one file for all worktrees. Failures are not.
3. What a program did that cannot be traced is taken from the names in its command and scripts, too much rather than too little.
4. Somebody at the computer comes first: idle priority, four jobs while a person or the game is there, twelve otherwise.
5. Uploads and releases keep the complete `tools\test.ps1`. It runs the same way, side by side and with every test accounted for, and uses
   remembered passes only when told (`-Reuse`). What it finds is remembered, so no other complete run is ever needed to teach the command.
6. A test file without a record is chosen when it names a changed file's path or a file name no other file has. Those that only name its folder
   are counted in the report, not run.

## What else was considered

- **A table of paths and tests** in the repository: short, but out of date with the next test, and nobody would notice.
- **Only the names a test's source mentions:** misses files found by listing a folder and those a harness opens. It remains the guess for a
  test without a record.
- **sccache or ccache for the compile tests:** they compile and link in one call, which neither caches. Not starting them helps more.
- **pytest with testmon and xdist:** traces Python lines only, no Lua, no compiler, no data files, and adds three packages.

## Consequences

A test that reads something no trace shows (a registry value, the network) can be remembered although it would fail now. The complete run
before an upload finds that. A new way for tests to read files needs a look at `suite_worker.py`.
