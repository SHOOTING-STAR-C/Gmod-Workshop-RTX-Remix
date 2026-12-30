# test.ps1

Runs every check in the repo. It is the gate for an upload and a release ([AGENTS.md](../AGENTS.md)). A pull request needs only what
its files can break: [`check.ps1`](check.ps1.md).

1. [`build.ps1`](build.ps1.md) `-NoTests`: C++ configure and build (left out with `-SkipNative`). It comes first because some Python tests
   check against the built `nlctl.exe` and bootstrap, and skip that part when nothing is built (R1-021).
2. [`check.py`](check.py.md) `--all`, side by side: the conventions ([`check_repo.py`](check_repo.py.md)), every registered C++ test of that build
   (CTest, which keeps apart those that must not meet) and every `test*.py` of every `tools/**/tests` folder, each file in a process of its own
   run from the folder above `tests`, as `python -m unittest discover -s tests` does. Long files are cut into parts. A test that never
   started is an error, so the parts together always are the whole file. Folders named `out`, `build` and `__pycache__` are left out.

Everything it runs is run again, whatever was remembered; `-Reuse` counts passes from the same inputs. Either way each pass is remembered, so
the one complete run an upload needs also teaches `check.ps1` what every test reads.

## Usage

```powershell
tools\test.ps1                  # everything, Debug build
tools\test.ps1 -SkipNative      # conventions and Python tests only (no compiler needed)
tools\test.ps1 -Config Release
tools\test.ps1 -Config Release -Reuse      # leave out what passed before with the same inputs
tools\test.ps1 -Config Release -Jobs 12    # so many at once; default 4 beside a person, 12 otherwise (lib\courtesy.py)
tools\test.ps1 -VisibleDesktop  # the tests' windows on the screen
tools\test.ps1 -Config Release -ReleaseTrust   # the gate of a v* tag's build, rehearsed locally
```

The report has a line for the conventions, one for the C++ tests, one for the Python tests, the last lines of everything that failed, and how
many tests were skipped for which reason: skipped is not passed.

`-ReleaseTrust` passes the switch to `build.ps1`, so the build trusts only the release keys, as a `v*` tag's GitHub build does, and every check then runs against that build: CTest, and the Python tests that cross-check the built `nlctl.exe` and bootstrap. Its build is marked as a rehearsal and never bundled; the next run without the switch builds the development tier again. It cannot be combined with `-SkipNative` or `-Reuse`. Run it, with `-Config Release`, before a release tag ([docs/TESTING.md](../docs/TESTING.md#the-release-trust-gate)).

Every step that runs test programs runs them on a desktop that is never shown, through
[`lib/hidden_desktop.py`](lib/hidden_desktop.py.md). No test
window or console reaches the screen or takes the keyboard focus
([docs/TESTING.md](../docs/TESTING.md#tests-on-a-hidden-desktop)). `-VisibleDesktop` sets
`NL_TESTS_VISIBLE_DESKTOP=1` for the run (put back afterwards) and passes the switch to `build.ps1`, so everything
runs on the screen's desktop as before. Where no hidden desktop can be made, each launcher says so in one line and
runs its command directly.

## Outputs

- Writes what `build.ps1` writes (`out\build\<preset>\`), Python `__pycache__` folders, and the
  evidence folders the integration CTests keep: `out\m4-synthetic\`, `out\m5-synthetic\` and
  `out\installer-tests\` (synthetic game roots only; never a real install).
- Each step runs with `TEMP`/`TMP` pointing at `out\tmp`, so test scratch (Python `tempfile`, child
  processes) stays inside the repo (AGENTS.md rule 9); the previous values are restored after each step.
- Exit code 1 if any step failed; every step still runs so one failure does not hide another.

## Adding tests

- Python: put `test_*.py` in a `tests` folder beside the scripts it covers, with a `.md` per test file.
- C++: add a `test_*.cpp` to [`loader/tests`](../loader/tests/README.md) and list it in that folder's
  `CMakeLists.txt` and `README.md`.
