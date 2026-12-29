# gmod_lamp.lua

Sandbox's lamp in an RTX session, in place of Sandbox's own file. In a start without RTX it runs Sandbox's file instead.
In RTX it makes no `env_projectedtexture` and draws no glow, because the lamp's light is path traced.

While Source draws, the lamp looks and shines like Sandbox's own:

- Its model is drawn with the engine's lighting, and the glow comes from Sandbox's file, which is read at the first use.
- Each player's own computer projects the light, with the place, colour, distance, angle and texture that Sandbox's server
  gives it, and Sandbox's limits in multiplayer. The server passes the texture on in the networked string `RTXLampTexture`.
- A lamp that already has a projected light from its server gets no second one.
- The hook that keeps these lights up to date exists only while Source draws. The return removes them all.

A lamp that is on does not get its lit skin, as before. No files, no exit code. Test: `tools/tests/test_fixes_switch.py`
(`lamps`).
