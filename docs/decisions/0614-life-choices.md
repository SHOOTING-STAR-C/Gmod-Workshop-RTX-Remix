# 0614. Keep deliberate choices through setting and voice migrations

27 December 2026 UTC · Local evaluation · Package only

## Problem

The previous switch reader interpreted a new value of 1 percent as the old Boolean true. The
production voice adapter could use one model's automatic assignment for another model with the
same filename. An explicit `bank="none"` record was invisible to that adapter. Saving the last
manual choice through a delayed batch could lose it at a map change.

## Decision

Only the legacy input schema interprets those switch values. New changes use a versioned file,
and a value entered during a session is always on the visible scale. A reset before EEER first
appears is also a choice. Corrupt and forward-version files are left intact. The older add-on's
source files are read only.

Use full carrier paths first. Never use a conflicting basename match. Preserve an explicit Life
choice, including silence. Treat a legacy `own` field that cannot distinguish voice from temper
as protecting both. A deliberate manual choice in the older add-on, including silence, can repair
an automatic assignment once. Store new explicit voice and temperament choices independently and
commit them immediately. Ordinary automatic assignments can still batch.

Transfer older settings only when the meaning agrees. The independent processed-damage threshold
has a host-only import button. Never put that number into the mortality control. Do not replay a
historical pain-duration transfer as a new override. Keep the viewer's facial profile independent
of host choices.

[Regression cases](../../tools/tests/test_hotloader_settings_recovery.py.md) load the production
adapter, use distinct paths with the same filename and exercise saved percentages, reset and reload.

## Failed saves and earlier versions

An incomplete or rejected write must not count as a completed migration. Save the
proposed settings together, then apply the values and record the transfer. Report a
failure locally and retry eligible transfers on a later startup. Verify the saved
bytes and avoid rewriting a confirmed identical edit. Batch automatically assigned
voices. Keep immediate acknowledgement for a deliberate selection.

An older build can still interpret a genuine one percent as an old on switch, and
can remove new ownership flags when it rewrites a file. An isolated evaluation
keeps separate preferences. To evaluate another version in the same test copy,
restore all original Life files together, including their previous absence.

Slider feedback stays immediate. Persist the first value, group changes during a
continuous drag within 80 ms, then flush on changing controls, shutdown or Lua
reload. A paused game can delay a pending write until the next timer tick. An
abnormal exit can lose the last unsaved part of a drag. This affects repeated
slider changes only. Switches, modes and individual model choices save immediately.
