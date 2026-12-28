# 0615. Read a newly published material through the shared cache reader

27 December 2026 UTC · Local evaluation · Package only

## Problem

The native four-thread cache test intermittently described a newly created VTF as damaged while
several actors loaded the same materials. A focused check holding the valid texture for 60 ms
reproduced the failure. The old path opened a standard stream and separately queried size by name,
although the rest of the cache already had a bounded shared reader.

## Decision

Use the existing shared read policy on Windows. Read the size and the 80-byte VTF header from the
same handle. The other platform uses one stream. Retain the signature, extent and size checks,
the streamed archive writer and the single-writer commit. Avoid loading every material into memory
to validate its header.

## Checks

The native shared-cache test now holds a valid file while rebuilding the material archive. It checks
the original bytes and the resulting archive, then requires a truncated file to fail validation.
The existing four-thread test also remains. The source patch is recorded with the other
[Hotloader edits](../../packages/model-hotloader/source/Source.md).
