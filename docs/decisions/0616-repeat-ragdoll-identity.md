# 0616. Keep repeated imported ragdolls visible on each client

27 December 2026 UTC · Local evaluation · Package only

## Observation

When a server created another ragdoll of the same model, clients could see the new generation
without the corresponding asset, rig and object count. One listen host missed five bindings
and its guest missed two. Both already had the character and valid bones. There was no visible
instance, the hand and voice controls were unavailable and the client could keep claiming an
actor after the host switched off Life. A collision warning at first mount was a separate event.
The observations do not establish why the engine omitted these networked fields.

## Decision

Keep the individual fields for prior clients. For a multiplayer `prop_ragdoll`, also publish a
single `MMDHLBodyID` record when a binding changes. It pairs the complete asset and rig keys with
the creation ID, generation, model checksum and measured object count. Reuse the existing discovery
mechanism. Check each original value that arrived. An explicit clear, a different rig, another
generation, another creation ID or a changed carrier invalidates the fallback. A provisional
client cannot set server identity. The record does not grant permission to pose or control a body.

Presentation, ownership, menus, rig lookup and collision previews read the same resolved identity.
There is no request from the guest, polling timer or additional per-frame search. One measured record
was 118 bytes before engine framing. Ordinary actors and single-player games need no extra record.
A new client with an older server can still encounter the original problem.

## Checks

The [client](../../tools/tests/test_hotloader_idle_frames.py.md) and
[server](../../tools/tests/test_hotloader_server.py.md) regressions check repeated, invalid and
unchanged bindings. A two-player trial must also exercise a fatal NPC handoff, simultaneous copies,
removal, new occupants of the same entity index, hand and voice assignment, release, reactivation
and a non-imported ragdoll. Count the server bodies and verify each client's rendered instance.
A cached model alone does not prove that an actor is visible.
