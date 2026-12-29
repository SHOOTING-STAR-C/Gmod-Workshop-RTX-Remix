# 0600. Keep VGUI and the Agency skyline in the correct passes

27 December 2026 UTC. Accepted with pull request #64 and corrected in its review on 28 December.
Follows [0599](0599-source-materials-on-the-live-device.md). Applies to the package on the
existing loader. [Field evidence](../handover/agency-sm3-report.md) from the owner's game.

## Vertex shader state

A programmable draw replaces the bound vertex shader. A subsequent fixed-function
draw can reuse exactly the same vertex declaration. The old declaration comparison
then left the program bound for VGUI. The first draw of a label could have the
right glyph texture and still produce a blank page.

In the GMod dual shader profile, [patch 0215](../../runtime/patches/0215-Restore-GMod-menu-vertices-and-trace-past-the-4K-ref.patch)
marks the fixed vertex shader dirty when binding a programmable one. The next
fixed draw rebinds its own shader. Consecutive fixed draws keep their cache.
The change requires no font recreation or change to the game's menus.

## Refraction and the end of the scene

Before translucency, Source copies the back buffer for refraction. On the field game
its destination was 1024 × 1024. Patch 0212 had recognised only 512 × 512. Finishing
tracing at the copy left the city, glass and weapon to draw over the completed scene
without its depth.

On the traced side of the dual shader profile, retain the whole-surface ARGB copy to
either observed square size while continuing to collect scene geometry. Since the
review the size is the game's own rule: 1024, halved until it fits the window, so
256 at 640 × 480 (patch 0231). While Source draws, the size no longer matters
([0642](0642-sources-finished-picture-and-its-memory.md)). The target must fit in
the back buffer and be smaller on at least one axis. Keep the existing treatment of
rectangle copies, full-size copies, readbacks and Source presentation. The runtime
sees the dimensions and format, so a different intermediate with identical
properties can also match. Keep the test narrow. `test_source_frame` has the
boundary cases.

## Source's sky camera

The Agency remaster draws the city at world scale and reapplies its visibility
settings before every frame. The [client controller](../../companion/nativeloader/lua/autorun/client/nativeloader_renderer.lua)
uses the remaster's stock mode during Source rendering on `gm_csgoagency`.
It saves the previous value and releases only a flag it set on the same
instance. The remaster retains its sky meshes, lights and scoped settings.
Returning to RTX restores the previous visibility and the full-scale city.
No installed map or remaster file changes. [0643](0643-the-order-and-the-limits-of-a-switch.md)
extends this to every map remaster of the project.
