# 0652. Restore material edits independently

29 December 2026 UTC. PR #64. Amends [0633](0633-lua-material-values-survive-a-switch.md).

## Evidence

In the first reviewed package, setting `$flags` on a temporary material and then clearing the
variable left an integer mask beside a missing value. In single-player Construct that stopped
the replay with 5 of 120 unrelated tints restored. A separate control restored all 120. The
ordinary Lua error total was zero because the controller caught the error. The old success
report was still visible.

## Decision

1. Replace the mask when the last setter is no longer an integer write. Track the bits changed
   by ordinary scripts separately from the combination of all changes used in RTX. A later edit
   to a different bit cannot import a tracing-only change into Source.
2. Protect each conversion and setter together. Count failures, continue with the other values
   and log a failed pass in the controller. The in-game probe checks for a fresh report.
3. Classify writes by the fixes and water directories, exact patch and entity filenames, and
   paired remaster entry points and scripts. Site 19 has a single known entry point. Ordinary
   files with `rtx` or `remix` in their names keep their changes in both views. This classification
   affects replay only. The render guard still validates the original write.

The [Lua tests](../../tools/tests/test_material_writes.py.md) cover interleaved flag changes,
unrelated names, a failed conversion and a cleared flag with other edits pending.
