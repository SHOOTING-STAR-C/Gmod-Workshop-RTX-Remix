# 0654. Mirrors follow each viewer

29 December 2026 UTC. PR #64. Replaces point 6 of [0646](0646-what-rtx-and-source-share.md).
The owner kept the guest delay in [0643](0643-the-order-and-the-limits-of-a-switch.md).

## Context

The extra camera from `func_reflective_glass` interferes with the traced picture. A blanket
filter for guests also made a solid mirror invisible in an ordinary Source view.

## Decision

Keep the host's local shader check. Give an ordinary guest the engine's normal mirror.
With the matching server add-on, a client reports whether it needs the extra view withheld
through the one-bit `nl_mirror_view_v1` channel. The server applies the filter only for the
sender. It remembers the current choice for newly created mirrors. It ignores a duplicate,
a malformed message or a message from the host.

Only the ordinary companion on a server that provides the channel sends it. The private
multiplayer bootstrap keeps its existing network restrictions. A queued change during the
20-second guest delay sends no update until the shader family actually changes. Old servers
keep their existing behaviour until updated.
