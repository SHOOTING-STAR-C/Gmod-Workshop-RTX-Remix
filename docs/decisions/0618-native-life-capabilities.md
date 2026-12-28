# 0618. Check stage motion and face controls separately

28 December 2026 UTC · Local evaluation · Hotloader client

## Problem

The stage-three body path compared a bridge's reply directly with the
number four. A bridge that returns a version as text could open the model
editor, then fail when voluntary movement stopped. A client supporting
model styles without a mouth mapper had an editor button that did nothing.

## Decision

Use one protected version reader for both features. Accept finite whole
versions, including their numeric text representations. Remember a valid
reply only for that getter. The body path can see a getter that first appears
after startup. If an adapter fails or returns an invalid value, use the
legacy limp body. The shared stage still advances normally.

Version four adds the involuntary body. Version six with a profile writer
adds model styles. Expose the mapping editor only with a callable mouth
mapper. A style change on a profile-only bridge remains valid. Do not
rewrite an existing mapping for an older client.

## Validation

Drive the real client through a stage-three change, revival and late
registration. Test numeric versions, text, missing and throwing getters,
invalid replies, a profile without a map and the complete current bridge.
The bundled bridge uses a number and provides both writers.
