# cl_arc9.lua

The RTX fixes' patch for ARC9. In path tracing it draws a weapon's parts with their own sub-materials, shows magnified
scopes through a path traced render target, and moves or skips the screen effects that ARC9 draws before and during the
view model, which would end path tracing before the gun. The comment at the top of the script explains each part.

While Source draws, ARC9 draws its parts, scopes, holosights and flares itself. Two things stay different from a game
without this package:

- The render guard does not let ARC9's lens shader through, so a scope's picture is drawn the way ARC9 draws it for a
  scope without that shader: no distortion at the edge.
- ARC9's blur while aiming stays off.

Settings: `rtx_patcher_arc9`, `rtx_patcher_arc9_dx_warning`, `rtx_patcher_arc9_parts`, `rtx_patcher_arc9_scopes`,
`rtx_patcher_arc9_scope_hash`. Status: `rtx_patcher_arc9_scope_status`. No files, no exit code. Tests:
`tools/tests/test_arc9_patch.py`, `tools/tests/test_arc9_scope.py`.
