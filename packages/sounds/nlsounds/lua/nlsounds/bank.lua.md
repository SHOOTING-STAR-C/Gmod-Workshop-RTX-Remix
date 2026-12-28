# Recording archives and physical effect data

The sound add-on includes this generated file to obtain the five archive
locations, first-use probes and definitions of physical effects. The probes
for the new nonverbal banks use their own versioned path. An older archive
therefore cannot satisfy a check for a newly numbered take.

Regenerate with the [sound builder](../../../../../tools/sound/build_sounds.py.md)
from the reviewed inputs. The file returns a Lua table. It does not mount,
play or write anything and has no separate process exit code.
