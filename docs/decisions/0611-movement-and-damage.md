# 0611. Separate passive response from mortality and prioritize current contact

28 December 2026 UTC · Accepted · Package only

## Problem

A processed-damage threshold in EEER ends voluntary responses. Life's weighted mortality setting
ends a ragdoll's life. Substituting either for the other could shorten the player's preferred
conscious and unconscious stages. The body solver also received the same multiplier at 160 and
200 percent. A short movement could wait for a slot and play after its cause was gone.

## Decision

Retain the [four stages](0576-four-stages-from-life-to-death.md). The host can opt into an
independent cumulative threshold for eligible ragdolls. `mmdhl_life_passive_after` starts at zero.
`mmdhl_life_passive_cap` limits each event's contribution. The crossing hit counts. The body can
remain in the involuntary stage without a death clock. A later mortal hit can start a clock and
an existing fatal plan keeps its remaining deadline. Revival clears the accumulated state. Normal
player and NPC health, rescue rules and manual control remain independent.

Use the current body pose and the direction of contact to choose the response. The joint nearest
the impact leads, followed by neighboring joints. Protect held and frozen parts. Resolve a voluntary
reach from its current position on release. Scale the requested joint excursion over the whole
slider, including one percent. Joint stops, torque limits and available air still apply. A quiet
sequence uses a reduced effort and its own pace. Quiet characters may still raise a shoulder or
crawl when they have a free limb. The host can change the chance, strength and seed.

Use the existing [joint solver](0591-impact-and-rest.md) and update schedule. The default limits
remain six moving bodies across these stages, four passive within those six, and four nerve responses
within the passive allowance. The host can adjust all three. Direct interaction, distance, visibility
and sustained pressure on the existing update budget determine priority. Drop an expired pulse and
release its slot. A sleeping body need not make up missed motions when it returns to view.

## Consequences

Wound reaches, injury grips, organic motion, brief stiffness, passive contact, spontaneous contractions
and movement during a standing fall have distinct switches. The owner selected On for
occasional muscle reflexes, brief tension before an ordinary fall and stumbling before
falling. Preserve any saved Off choice. Weapon grips and bracing still work when the
player disables a reaction. An isolated client corpse has no authoritative
damage history. Its movement continues to use the shared stage plan and physical contact.

[Motion regression cases](../../tools/tests/test_hotloader_motion_recovery.py.md) cover the different
thresholds, direct contact, energy balance, held limbs, duration endpoints and crowded scenes.
