# cl_map_markers.lua

Client script of the RTX fixes. It places a small mesh with the texture `rtx/marker` at the map's first spawn point, so
that a Remix mod can attach something to a fixed place. Remix hides that texture. Source would show a green box there, so
the marker's drawing hook exists only while the game path traces. The markers themselves are made in both renderers.

`rtx_marker_debug 1` shows them for debugging. No files, no exit code. Test: `tools/tests/test_fixes_switch.py`
(`markers`).
