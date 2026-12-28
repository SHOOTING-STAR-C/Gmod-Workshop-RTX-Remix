# Nonverbal take index, part 1 of 4

The sound add-on includes this generated table on the server and client
when assembling the [voice index](voices.lua.md). Entries identify playable
moments, durations and compressed mouth envelopes. Splitting the index
keeps each Lua file small enough for guest delivery.

Regenerate all parts from the same reviewed masters with the
[sound builder](../../../../../tools/sound/build_sounds.py.md). The module
returns its part of the table and has no other side effects or exit code.
