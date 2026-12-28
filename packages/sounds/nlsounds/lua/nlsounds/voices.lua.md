# Voice definitions

Loaded by the sound add-on in both realms. The generated table associates
voice identifiers, timbre and cue definitions with the numbered take tables.
The definition order must agree across server and client. The raw recordings
remain in the separate archives and the selection logic is in [pick.lua](pick.lua.md).

Use the [sound builder](../../../../../tools/sound/build_sounds.py.md) to regenerate
the tables together. Loading this table changes no persistent settings, starts
no sounds and has no process exit code.
