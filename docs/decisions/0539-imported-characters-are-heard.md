# 0539. Imported characters, their voices and their contacts

Revised 28 December 2026. Replaces the previous rules for stock speech and recording selection.
The package uses the five archives in [0538](0538-the-packages-sounds-are-a-part-of-their-own.md) and the breathing mix in [0569](0569-breath-is-heard-close-by-only.md).

## Decision

1. Measure contacts where the body is simulated. Group the strongest distinct limb contacts
   per tick and send compact events for networked bodies. Local corpses use the same contact
   logic. Select the actual performance and playback level at the listener.
2. Give each contact one owner. Replace a matching stock impact only where the needed resources
   are available. Keep the surface response, unrelated paths and the original scrape until a
   replacement slide is active. Transfer a body without leaving the previous owner's slide
   running. Water contacts use the water system when enabled.
3. Carry the chosen voice with the character. Preserve a saved silent assignment and explicit
   model choices through handoffs and migrations ([0614](0614-life-choices.md)).
4. **Preserve ordinary game speech by default.** Recognized injury sounds default to replacement
   when available. Each setting offers original, replace and mute. An unknown line stays intact.
   In replacement mode, an unavailable or failed performance leaves the original available.
   Match one injury to one response. Ordinary speech and player voice chat retain lip motion.
5. Trigger movement from the event, independently of audible volume. Time the mouth to the
   selected recording and its playback pitch. End the corresponding movement when interrupted
   or finished. Protect a nearby direct response when the available channels are occupied.
6. Let listeners choose their mix. Check the resources present for each contact and listener.
   Preserve stock feedback for guests missing the necessary sounds. Keep the normal five
   reaction voices and one nearby breathing source as separate budgets.
7. **Select performances by their content and quality.** The forty adult voices were designed
   from text. No voice was cloned. The owner chose nonverbal reactions for this release.
   Voiced exertion, a gasp or a sustained cry can qualify. Review the sound, identity, timing,
   clipping, noise and repetition consistently across the roster. A transcription, voice
   category or elapsed time alone cannot disqualify a take. Retain complete endings and split
   separate performances at their boundaries. Keep dialogue and lexical interjections outside
   the custom banks. This choice applies to the current recordings. It imposes no permanent
   ban on future dialogue.

## Consequences

The listener can tune injury, fear, effort, social sounds, contact and displaced air separately
from ordinary breathing. Shoes keep stock steps. Bare feet and heels need a usable replacement.
The five archives, clip index, playback tests and speech fallback checks are described in [0613](0613-nonverbal-reactions.md).
