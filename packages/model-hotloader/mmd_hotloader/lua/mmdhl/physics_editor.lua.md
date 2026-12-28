# physics_editor.lua

The ragdoll context menu and `mmdhl_physics_editor_open` command open the
editor for a selected imported ragdoll. The client checks eligibility with
`CarrierBodyCount` on multiplayer copies, so a repeated 18-body rig remains
editable. The server checks permissions and the current base key before
building a test copy or replacing a body. Saved defaults go to
`data/mmd_hotloader/fit_overrides`. Rejected requests report their reason
through the editor. This script has no process exit code.
