# 0621. Verify tempered glass in the renderer that draws it

28 December 2026 UTC · Accepted · Test tools only

## Evidence

The Modern House run on the previous Workshop package at `ef7d6f351` and the
Life recovery both opened pane 37 without creating individual Lua debris
records. On the previous package the native path reported 13,043 settled
grains and 73 mesh regions. The rigid piece count stayed at zero. The
tempered pane implementation in [0568](0568-loose-glass-gives-way.md) sends this material directly to the
native renderer.

## Decision

Keep the existing map, camera, weapon, window choice and normal shot. Count
rigid debris using its existing IDs and draws. For the native path require
the selected pane's own successful tempered sheet handoff, newly settled
grains, new rendered mesh regions, a positive draw time, no new refusals and
a grain impact near the target. Continue to require a real opening, Jolt,
the probe's completion and a healthy game session. A spawned annealed pane
still has to pass its own rigid-piece checks.

Report the two kinds of observations separately. Native mesh regions are
world counters. The target ID and local hit observations help associate the
break with the selected window. They cannot assign each grain to a pane.
Exercise rejection of missing data, stale counters, another target and
unrelated debris in the [release QA tests](../../tools/tests/test_release_qa.py.md).
