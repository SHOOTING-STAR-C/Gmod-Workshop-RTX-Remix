# 0656. Restore the private listen test setting

29 December 2026 UTC. Test driver only. No change to the loader or package.

GMod omits default values when writing its settings. A private two-client mirror
check used `sv_allowcslua 1` for observation. Replaying the original settings at
quit kept that value because the original file had no line for it. The next
field run's configuration differed by that one line.

When the saved file omits the setting, the [test driver](../../tools/poc_session.py.md)
now adds its default of 0 to the temporary restore script. Explicit values are
left alone. Only the game writes the resulting configuration. The driver's
shared function covers both normal test sessions and the GMod MCP host.
Compare the post-exit configuration with the pre-test backup. A delivered
command alone cannot prove that all values were restored.
