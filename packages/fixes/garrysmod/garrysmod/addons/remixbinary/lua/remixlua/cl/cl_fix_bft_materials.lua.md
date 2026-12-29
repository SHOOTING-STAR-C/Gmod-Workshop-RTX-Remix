# cl_fix_bft_materials.lua

Client script of the RTX fixes for weapons with BlueFlyTrap's imitation of PBR. Path tracing has no use for the darkening
of the base texture by its alpha channel and shows the additive colour layers (`_ch`, `_ch_r`, `_ch_g`, `_ch_b`) as white
patches. The script takes the darkening off and hides those layers, each material once, when an entity appears and in
scans after the map start and after the player spawns.

Source draws these materials as their author made them. While it does, the script changes nothing, and the slots it had
hidden on entities go back to what the server set, or to the model's own material. On the return the companion writes the
changed values again with everybody's
([`_nativeloader_material_writes.lua`](../../../../../../../../../companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua.md)).
The script then scans the map's entities once more, for materials that first appeared in Source and for the slots.

Commands: `rtx_fix_bft_material <material>`, `rtx_hide_bft_channel <material>`, `rtx_scan_bft_channels`. No files, no exit
code. Tests: `tools/tests/test_material_pipeline.py`, `tools/tests/test_fixes_switch.py` (`weapons`, `viewmodels`).
