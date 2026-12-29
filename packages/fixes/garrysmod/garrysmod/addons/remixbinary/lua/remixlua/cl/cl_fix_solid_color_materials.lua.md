# cl_fix_solid_color_materials.lua

Client script of the RTX fixes. Remix knows a texture by its content, so all textures of one plain colour are the same one
to it, and a replacement for one of them would show on all. The material pipeline
([cl_material_pipeline.lua](cl_material_pipeline.lua.md)) hands every material to this script. One whose `$basetexture` is of
a single colour gets a render target of its own in that colour. Two of its corners differ a little by the material's name.

The module's check (`HashCollisionFixer.CheckSolidColor`) reads and unpacks the whole texture file. A loaded texture above
512 pixels is therefore left out without asking, and the answer for a texture is kept until the map changes. A change of
renderer makes the materials anew, not the files: `ClearCache(true)` forgets the materials alone, so each colour is painted
and bound again without a file being read.

`rtx_fixsolidcolor_enabled 0` turns it off, `rtx_fixsolidcolor_debug 1` prints what it does. Commands:
`rtx_fixsolidcolor_stats`, `rtx_fixsolidcolor_process`, `rtx_fixsolidcolor_test <texture>`, `rtx_fixsolidcolor_clear`, which
forgets the files' answers too. No files, no exit code. Test: `tools/tests/test_solid_color.py`.
