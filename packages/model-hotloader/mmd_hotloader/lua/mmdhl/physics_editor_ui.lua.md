# physics_editor_ui.lua

The client editor keeps the current rig, changes and undo history in memory
while the window is open. The local preview uses the native fitting module
when available. The window compares `CarrierRigKey` to the server's base key
before applying a draft. It offers a refresh for a changed model. A request
to apply a draft, build a test copy or save a default goes to the server
through `physics_editor.lua`. Errors appear in the window. This script has no
process exit code.
