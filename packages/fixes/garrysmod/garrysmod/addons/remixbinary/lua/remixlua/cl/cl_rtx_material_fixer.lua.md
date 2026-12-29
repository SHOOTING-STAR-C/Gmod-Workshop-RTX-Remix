# cl_rtx_material_fixer.lua

Part of the RTX fixes, under the same licence as the rest of this part.
The client loads this script at map startup. It supplies a backing texture to
VGUI's solid brushes when `rtx_fixgui` is enabled. With `rtx_fixmaterials` it
gives the particle and effect materials that have no base texture one to trace.

The scan reads the material files of `materials/particle` and `materials/effects`
and opens only a material whose file names no `$basetexture`, or that is not
written like one. To open them all loaded every texture of both folders, and the
game kept those until the map changed.

Source shows all of these materials as they were made. On the return to RTX the
companion writes the scan's changes again with everybody's values, and this script
rebuilds the VGUI backing if `rtx_fixgui` is on. It does not scan again. Only a map
that started in Source is scanned then, on its first return. The manual commands
are `rtx_fixgui_fixnow` and `rtx_fixmaterials_fixnow`; they do nothing while Source
draws. This script changes live materials and writes no files. It has no process
exit code. Test: `tools/tests/test_fixes_switch.py` (`particles`).
