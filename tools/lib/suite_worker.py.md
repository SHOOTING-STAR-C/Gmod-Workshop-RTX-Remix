# suite_worker.py

Runs tests of one module for [`check.py`](../check.py.md), in a process of its own, as `python -m unittest discover -s tests` in the folder
above `tests` would. Started with one argument, a JSON file:

| Key | Meaning |
|---|---|
| `module`, `group` | The test module and the folder above its `tests` folder |
| `only`, `without` | The ids to run, or those to leave out; neither: all |
| `scratch` | The folder whose files are never noted (`out\tmp`) |
| `lua_trace`, `compiled` | Where [`suite_trace.lua`](suite_trace.lua.md) and `cl.exe /sourceDependencies` wrote what they read |
| `result` | Where the result goes |

**Writes** the result as JSON: `loaded` (every test id of the module), `results` (id: outcome `ok`, `skip`, `bad` or `lost`, seconds, reason),
`bad` (id, kind, traceback), `used` (processor seconds, most memory in MB and number of processes of the whole job), and what was looked at:
`read` (files opened), `asked` (files and folders asked about), `listed` (folders), `children` (programs started, their command and folder)
and `scripts` (the text of scripts in the scratch folder those ran).

Files are found with a Python audit hook, which sees every open and listing in the process, and with wrappers around `os.stat`,
`os.path.exists` and their like. The process puts itself into a job object: whatever a test leaves running ends with it.
**Exit:** 0 all passed, 1 something failed, 2 wrong call.
