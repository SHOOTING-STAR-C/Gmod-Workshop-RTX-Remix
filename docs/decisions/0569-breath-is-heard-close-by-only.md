# 0569. Quiet breathing and independent reaction levels

Revised 28 December 2026. The owner found breathing too loud and requested that the recovered
version keep the close, quiet mix. The earlier rule comparing other recurring sounds to a
footstep was an implementation choice. It no longer governs their level.

## Decision

1. Measure distance to the mouth, using the head bone or the eye position as a fallback.
   `Voice.AT_EASE` is 24 Source units and `Voice.BREATH_RANGE` is 100. The selection radius
   varies with the current state. The separate gain curves in `life_sound.lua` shape the
   selected breath. Their fade endpoints do not extend the selection radius.
2. Let the audible effort after running fade within ten seconds. The chest and the breath
   sound have independent timing. Leave visible breathing available with audio off.
3. Play the nearest eligible audible breather. Exclude the local player's own first-person
   breath. A silent source must leave room for another eligible character. A handoff can
   continue the same stroke without starting a second one.
4. The breath master starts at 45 percent. Resting and exertion multipliers each start at
   100 percent. Keep the listener's saved levels. These defaults preserve the established
   quiet mix.
5. **Mix other sounds for the event.** Injury, fear, effort, social reactions, contacts and
   displaced air have their own controls. Voiced effort is available for conscious reactions.
   A footstep can help judge distance in a listening test. It sets no ceiling on a shiver,
   sigh, hum, strain, cry or impact.
6. Compare the selection, level, distance, duration and first-person behavior with the
   previous mix. Check real playback as well as gain coefficients. The recovery comparison
   matched all 4,000 paired breathing cases. Those checks cover the tested inputs and cannot
   predict every listener's loudness.

## Scope and evidence

The scheduler is in `mmdhl/life_voice.lua` and the mouth position and gain calculation are in
`mmdhl/life_sound.lua`. See [0539](0539-imported-characters-are-heard.md), [0613](0613-nonverbal-reactions.md) and the
[recorded results](../handover/alive-reevaluation.md#results-from-the-isolated-evaluation).
