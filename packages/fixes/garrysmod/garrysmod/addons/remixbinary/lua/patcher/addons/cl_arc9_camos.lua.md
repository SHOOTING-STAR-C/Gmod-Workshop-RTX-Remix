# cl_arc9_camos.lua

The RTX fixes' guard for ARC9's camouflage (ADR 0387). In path tracing a part with a camo gets a flat black or white pass
from the fixed shaders, so the guard takes the camo's texture off again after each bind of the material and refreshes the
material once. Path tracing never showed the camo itself. While Source draws, the guard rests and the camo shows.

Settings: `rtx_patcher_arc9_camos`, `rtx_patcher_arc9`. Status: `rtx_patcher_arc9_camos_status`. No files, no exit code.
Test: `tools/tests/test_arc9_camos.py`.
