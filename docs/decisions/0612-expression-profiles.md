# 0612. Use measured expression profiles on the active face

27 December 2026 UTC · Local evaluation · Package only

## Problem

The active ragdoll's face controller correctly yielded when Life owned the character. The important
controls lived on the writer that had just stepped aside. A player could pick a hit style or turn
down fear and see the same expression. A manually held mouth and an automatically selected alternate
mouth could also disagree about which region they occupied.

## Decision

Pass the applicable expression strengths, hit style, gaze controls and timing preferences to the
native writer. The older seven options still travel as a group understood by earlier binaries. Older
clients identify unavailable local features on the settings pages. A viewer may choose a model
profile and map individual mouth slots to Automatic, Off or a compatible shape. The editor shows
only mappings that the native writer accepted. It keys choices by the full asset identity. Matching
EEER mouth assignments can supply defaults without acquiring another animation controller.

Fit the additional shapes once, on the loading thread. Classify shared eye materials once for both
sockets. Keep the two sockets' measured travel and the automatic expression budgets. Tears, sweat
and blush have independent model choices. Fitted effects respect the measured geometry. Manual
poses remain available regardless of an automatic choice. A rig without an appropriate shape uses
the compatible channels it actually has.

Repeated hits can reinforce one episode. The host controls the refresh window and maximum extension,
initially 600 and 1,500 ms. Releasing a captured pose gives control back to the live expression.
Elapsed lip time follows the recording even on slow distant updates. A changed eye target produces
one opportunity for a covering blink. A long settling interval completes before the eye sleeps.

## Combat expression

Enemy composure is a host control. At zero a hostile character can express the full ordinary response.
At 100 it has the previous combat expression. The starting point is 50. The fear blend accounts for
the separate changes to the target and the displayed weight. Disposition, aggression, pursuit and
weapon tasks remain independent. Expression and pain controls can reach zero while physical effects
such as a jaw settling under gravity remain available.

See [the native interface](../../packages/model-hotloader/source/LIFE.md) and
[the client tests](../../tools/tests/test_hotloader_face_recovery.py.md).

## Seeing the result

The mapping editor sits beside the selected actor. It hides and restores the library
it opened from, keeps the model profile and reactions above its scrolling list and
guards commands by asset, instance and generation. A trial is a real host action.
Light hit triggers a reaction, Startle calls for attention and Comfort can wake a
character. The server retains its normal permission checks. Closing the editor does
not reset the chosen profile. Reset clears only the local mappings and effect choices.

## Editor lifetime

An editor refresh runs during construction and again after its creator
returns. Keep its changing references as table fields to avoid the previously
documented [LuaJIT lifetime issue](0521-code-compiled-while-loading-is-thrown-away-once.md).
The control path also checks the native entry points and numeric interface
version before exposing the editor.
