# test_surface_driver.py

Runs [surface_driver_harness.lua](surface_driver_harness.lua.md) on the packaged driver and settings page: the surface
materials settings, what the game script names to the converter, and the menu page. Skipped without LuaJIT.

```powershell
cd tools; python -m unittest discover -s tests -p test_surface_driver.py -v
```
