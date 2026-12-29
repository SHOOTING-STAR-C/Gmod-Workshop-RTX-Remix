# cl_viewmodel_materials.lua

Client script of the RTX fixes. Twice a second it looks at the local player's view models, hands and the attachment
models of the active weapon (ARC9, TFA, the SWEP Construction Kit, CW 2.0, ArcCW). Every material it has not met goes once
through the Lua fixers, the BlueFlyTrap fix and the automatic categories. Weapon patches hand it materials it cannot read
from an entity, such as ARC9's stickers (`RTXViewModelMaterials.ProcessMaterial`), each only once a session.

It does nothing while Source draws. A change of renderer makes every material anew and the material pipeline starts over,
so the script forgets what it has met: after the return the weapon in hand goes through again, and any other one when it is
drawn. What the fixers wrote before comes back at once with everybody's values
([`_nativeloader_material_writes.lua`](../../../../../../../../../companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua.md)),
but for the solid colours, which are painted. A category belongs to its texture and has stayed.

`rtx_viewmodel_materials 0` turns it off, `rtx_viewmodel_materials_status` prints its counts. No files, no exit code.
Test: `tools/tests/test_fixes_switch.py` (`viewmodels`).
