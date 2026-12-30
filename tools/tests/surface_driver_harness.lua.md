# surface_driver_harness.lua

Loads the RTX fixes' surface materials driver (`cl_rtx_topbr_conversion.lua`) and then the menu pages
(`cl_rtx_settings.lua`) under a fake GMod, without a game. Checks the settings' defaults and a saved value; what is
named to the converter, with which kind, only once a map and never while `rtx_pbr` is 0; changed models, skins,
materials and submaterials; new entities; the commands; and the page "Surface materials (PBR)": its live numbers, the
percent sliders, the looked-at surface and its correction, "Back to defaults" and the greying.

Usage: `luajit tools/tests/surface_driver_harness.lua <cl_rtx_topbr_conversion.lua> <cl_rtx_settings.lua>`. Reads only
its two arguments. Prints `PASS surface materials: ...` and exits 0, nonzero on a failed assertion. Run by
[test_surface_driver.py](test_surface_driver.py.md).
