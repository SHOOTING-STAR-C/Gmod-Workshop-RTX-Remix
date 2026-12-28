# 0620. Count a return glance when the server sends its target

28 December 2026 UTC · Local evaluation · Life server

## What went wrong

A character can raise a hand and glance down at it. A nearby character can
look over during that gesture. The reply and the look down could both be
due on one server turn. The second action replaced the reply before its
target reached the networked state. The actor then waited the normal
interval between successful exchanges. A queued nod could still follow.

## Decision

Schedule the return after a pending idle hand glance. Keep both movements
and the original timing of exchanges that do not overlap. An explicit gaze,
a live threat or manual control takes precedence. Discard a reply if its
original partner has left. Only acknowledge a reply when its matching
entity target survives to the networked look. An associated nod follows
an acknowledged reply. No new timer or network field is needed.

## Evidence

The original timing check remains in place. A separate two-character
fixture exercises the colliding deadlines, verifies the outgoing target and
checks a manual gaze and removal of the partner. The original and previous
local packages failed the collision in all 24 seeded repetitions. The
corrected writer passed all 24. See the [research notes](../RESEARCH.md).
