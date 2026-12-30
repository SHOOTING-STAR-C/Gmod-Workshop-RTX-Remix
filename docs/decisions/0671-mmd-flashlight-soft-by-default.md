# 0671. Soft light by default for the MMD flashlight

At the user's request on 2026-12-30, this supersedes the MMD default in
[ADR 0670](0670-rtx-flashlight-shadows.md). The MMD flashlight starts with **Cast RTX shadows**
off, keeping the broad light until the player opts in. Both MMD panels still share the saved
`mmd_vmd_npc_flashlight_shadow_focus` setting. The player flashlight and Source shadows keep
their defaults.
