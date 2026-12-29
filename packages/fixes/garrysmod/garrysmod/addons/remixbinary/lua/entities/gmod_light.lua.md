# gmod_light.lua

Sandbox's light in an RTX session, in place of Sandbox's own file. In a start without RTX it runs Sandbox's file instead.
Its `DynamicLight` works in both renderers. RTX draws no glow around the light. While Source draws, the model has the
engine's lighting and the glow comes from Sandbox's file, in a hook that exists only then. No files, no exit code. Test:
`tools/tests/test_fixes_switch.py` (`lights`).
