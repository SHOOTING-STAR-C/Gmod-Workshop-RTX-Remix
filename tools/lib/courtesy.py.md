# courtesy.py

How much of this computer a check or a build may take. The user could not work beside our builds on 2026-12-30, so a person comes first:

| Who is there | Jobs at once |
|---|---|
| The user's own game runs (`...\steamapps\common\GarrysMod`), or a key or the mouse moved within 5 minutes | 4, or a quarter of the processors if that is less |
| Nobody | 12, or half of the processors if that is less |
| GitHub's build server | All |

Fewer when memory is short: 4 GiB stay free, and each job may need one. `step_back()` gives the process idle priority, which all it starts inherits. `room()` is false while less than 4 GiB of memory are free.

```powershell
python tools\lib\courtesy.py            # 4 at once: somebody is at the computer
python tools\lib\courtesy.py --number   # 4 (what build.ps1 asks)
```

**Exit:** 0. It changes nothing.
