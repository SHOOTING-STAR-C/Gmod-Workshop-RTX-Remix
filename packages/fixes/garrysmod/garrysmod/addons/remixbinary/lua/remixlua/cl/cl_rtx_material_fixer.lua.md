# cl_rtx_material_fixer.lua

Part of the RTX fixes, under the same licence as the rest of this part.
The client loads this script at map startup. It supplies a backing texture to
VGUI's solid brushes when `rtx_fixgui` is enabled. It also applies the optional
particle and effects fixes controlled by `rtx_fixmaterials`.

The return to RTX rebuilds the VGUI backing after the fixed shader family is
ready. It respects the current value of `rtx_fixgui` and leaves the particle
and effects scans at startup. The manual commands are `rtx_fixgui_fixnow`
and `rtx_fixmaterials_fixnow`. This script changes live materials and writes
no files. It has no process exit code.
