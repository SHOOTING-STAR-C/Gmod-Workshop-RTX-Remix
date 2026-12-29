# cl_build_progress.lua

The box that shows how far the RTX fixes' custom renderers are with building their meshes. It looks at the builders at most
ten times a second and closes when they are done. The builders rest while Source draws, so the box is taken away then and
comes back with the work after the return. No files, no exit code. Test: `tools/tests/test_fixes_switch.py` (`progress`).
