# Life and Feelings and standalone EEER

27 December 2026 UTC · Local evaluation · `codex/alive-recovery`

## Distribution

28 December 2026 UTC. The owner subsequently approved installation, then merge
and publication. This supersedes the local scope of the evaluation below.
[Decisions 0610 through 0620](../decisions/README.md) cover the recovered
behavior. The RTX item is [3829070317](https://steamcommunity.com/sharedfiles/filedetails/?id=3829070317).
Standalone [EEER](https://steamcommunity.com/sharedfiles/filedetails/?id=3667904171)
continues to have its own package and [source](https://github.com/SheepyLord/enhanced-entity-expression-response).
The renderer remains at the pre-experiment version. The normal publisher
includes the existing signed 1.1.1 update files omitted from the private build.
There is no new loader release. Only the five reviewed nonverbal archives go
into the RTX package. All sound recordings stay outside this repository.

## Corrected decisions

On 28 December the owner explicitly requested direct corrections to the earlier records,
including the rules attributed to the owner without supporting instructions. The records
below replace those rules in place. This exception applies to the listed records for this
round. The index retains its original historical descriptions and marks the corrected
behavior in the status column. Follow the linked records for current behavior.

| Record | Current decision |
|---|---|
| [0531](../decisions/0531-life-and-feelings-of-imported-characters.md) | Duration and expression are player choices |
| [0535](../decisions/0535-active-ragdolls-tell-the-life-layer-what-happens.md) | Life receives controls from Active Ragdoll |
| [0537](../decisions/0537-the-life-of-a-character-is-made-in-the-natives.md) | Profile and pose ownership apply |
| [0538](../decisions/0538-the-packages-sounds-are-a-part-of-their-own.md) | 7,577 recordings in five archives |
| [0539](../decisions/0539-imported-characters-are-heard.md) | Original speech stays on by default. Injury replacement is separate |
| [0563](../decisions/0563-hostile-means-hostile-and-whoever-is-stood-on-gets-free.md) | Hostility and facial composure are separate |
| [0564](../decisions/0564-the-last-moments-and-what-is-left-of-a-body.md) | Movement options and budgets are adjustable |
| [0566](../decisions/0566-a-breath-one-can-see-and-a-body-that-is-no-doll.md) | Visible and audible breath are independent |
| [0569](../decisions/0569-breath-is-heard-close-by-only.md) | Quiet breathing with separate reaction levels |
| [0576](../decisions/0576-four-stages-from-life-to-death.md) | Four stages requested. Durations are adjustable defaults |
| [0577](../decisions/0577-what-strikes-the-dead-shows.md) | Full response slider and gradual air recovery |
| [0582](../decisions/0582-faces-that-answer-a-blow-and-finer-holes.md) | Contact and fit determine movement |
| [0586](../decisions/0586-live-face-snapshots.md) | Oversized overlays use a fit test |
| [0588](../decisions/0588-faint-and-settle.md) | Contact priority and the passive threshold are independent |
| [0590](../decisions/0590-expression-through-a-fall.md) | Hit refresh, lip timing and jaw support |
| [0591](../decisions/0591-impact-and-rest.md) | Adjustable movement and interruption |

The owner requested quiet breathing, independent reactions, a longer four-stage
sequence and nonverbal recordings for this release. The previous universal volume
limit, exclusions based on the type of voice, short duration rule and expression
prescriptions were implementation choices. Rig geometry, manual ownership, available
audio, performance budgets and physical support still affect what can be seen or heard.

## Scope

The comparison starts at `9a81092ee`. The full source tree matches `cd86009b8`,
including the renderer, earlier upload optimizations and the corrected masks.
The temporary SM3 rollout was reverted outside this work. Its pilot timings are
excluded. The other independently maintained project is on `codex/eeer-recovery`.
Its local GMA is separate. A cached Workshop version and an updated loose add-on
can be different products. Identify the actual mounted code for both realms.

The player requested only nonverbal recorded reactions for this evaluation.
The former dialogue experiment and recognizable lexical interjections remain
outside the candidate. Stock speech, player chat and their lip handling remain.
The evidence establishes software behavior and source history. It does not
establish an earlier author's intent. No field installation or publication.

## Implementation

| Change and decision | Working paths and effect |
|---|---|
| [Actor ownership](../decisions/0610-life-ownership.md) | `life.lua`, `life_server.lua`, `life_client.lua` and the Active, Face Poser and EEER adapters keep one live writer. A controller releases manual regions on capture. Resume returns the pose to the character. Same-entity returns republish the state. A client-only timeline survives a display change. |
| [Damage and movement](../decisions/0611-movement-and-damage.md) | `life_model.lua`, `life_last.lua` and `life_body.lua` keep cumulative damage, a fatal injury, temporary loss of awareness and a settled body distinct. The nearest useful limb leads an impact. Remaining air falls smoothly. Physical and scheduling limits remain explicit. |
| [Profiles](../decisions/0612-expression-profiles.md) | The [version 6 interface](../../packages/model-hotloader/source/LIFE.md) connects real preferences, measured morphs, region ownership and handoffs. The editor uses the subject's complete identity. No model files are edited. |
| [Voice selection and stock fallback](../decisions/0613-nonverbal-reactions.md) | `life_voice.lua`, `life_sound.lua`, `nlsounds` and the [sound builder](../../tools/sound/build_sounds.py.md) give each character a selection history, prioritize interaction and keep previous speech files under different paths. The confirmed local sound and its clock determine playback. |
| [Saved choices](../decisions/0614-life-choices.md) | Versioned migration, full-path lookup, individual slot overrides and write verification. Seven languages cover the main controls. A server setting and a listener setting remain separate. |
| [Material read](../decisions/0615-shared-derivative-read.md) | The same verified shared open covers a freshly supplied texture's header. A partial header still fails. |
| [Repeated multiplayer spawns](../decisions/0616-repeat-ragdoll-identity.md) | A generation-bound lookup supplements missing network fields without a new recurring actor search. Server permissions remain authoritative. |

The native source snapshot, its [patch sequence](../../packages/model-hotloader/source/Source.md),
the four native files and two generated identity records belong together. An
incremental build once retained an old object despite a newer staging copy. The
independent mid-transition check caught it. The replacement build recompiled all
eight changed source and test inputs. The archive check compares its actual DLL,
worker and both identity records to that output.

## Selection and compatibility

The five archives now carry 7,577 physical recordings. The 6,032 voice and air
files serve 40 designed voices in 43 cue groups. A shared path counts once. The
remaining 1,545 body and environment files are unchanged. The current release has
6,067 physical files. Additional aliases increase the selection for a cue without
inflating either count. The sound part's [inventory and provenance](../../packages/sounds/README.md)
describe the finished media. The masters and listening notes remain private.

An original conversion shortened 118 existing sources. Among those, 114 contained
recognizable words. The other four have their missing endings back. Of 1,327
originals, 887 are present at full nonverbal duration, including eleven earlier
holds. All 55 previously held effort clips have a context. Voiced effort is
independent from resting breaths. There is no automatic request to a voice service.

The default quiet breath master, single nearest breather, resting range, peak
effort range and recovery interval stay at 45 percent, one, 24 units, 100 units
and ten seconds. Keep the distinction between the gain of a source, its projected
level, the duration of a pitched recording and the recorded mix. A timer ending
accurately does not prove that audio reached the device.

## Validation and limitations

The [testing notes](../TESTING.md) describe the scenarios and the
[observations](../RESEARCH.md) distinguish synthetic tests from gameplay. Run
`python tools/check_repo.py` and the standard Release test pipeline on the
isolated checkout. Repeat the native tests, then package and recheck the actual
delivery. Use the [local diagnostics](../../packages/model-hotloader/mmd_hotloader/lua/mmdhl/life_trace.lua.md)
on a test installation. Control the random seed for comparisons, leaving the
default stochastic for normal play.

A model needs a valid skeletal fit and suitable geometry. An inherited
mapping may only name compatible mouth channels. A fully occupied queue with all
distinct high-priority contacts still has a finite capacity. The earliest
unsupported standalone version cannot steer a player's imported corpse. The
current standalone handles the player controller. Test missing and partially
shared effects independently from the character banks.

## Local delivery only

During evaluation, Defender quarantined the unmodified signed-release update
component in a disposable cache and build inputs. No determination was made about
that alert. Leave quarantine, protection, the public recipe and automatic
publication controls untouched. The local comparison and candidate omit the
**entire four-file optional loader update**. Both use the existing development
bootstrap. The comparator's 2,696 other files match the released hashes exactly.
An evaluation package cannot replace a loader update. Do not promote either
GMA. Any public release needs a separate decision about the upstream component.

Use only a newly verified test copy with private settings. Closing that copy ends
the trial. Keep earlier settings separate, especially when an older build may
reinterpret a one-percent value or rewrite model ownership flags. Direct edits to
a repository linked to a personal game affect that game. Leave that checkout alone.

## Follow-up on 28 December 2026 UTC

A [geometry check](../decisions/0617-voiced-mouth-shapes.md) compared 133
fitted models at two strengths. Forty-two had two closing-only shapes. The
following test compared the actual displaced lips through recorded cries.
The final pass also checks role swaps after disabling vowels. Removed and
remapped openings are explicit editing choices.

The body adapter now relinquishes physical sounds when the host releases a
character group. In a simulated handoff, the preceding candidate played both
sound handlers on 24 of 96 contacts. Standalone EEER also distinguishes actual
stock impacts from unrelated effects, recognizes blink aliases without a static
file on the guest, and selects only body, flesh or fall recordings that the
listeners share. Decisions for overlapping limbs keep their contact origin.

Selecting the same voice or expression profile repeatedly no longer rewrites
the same file. During a slider drag the first value saves immediately. Changes
within 80 ms share a write. Closing normally flushes a pending edit. A hard
crash can lose the last change in that window.

## Repository checks on 28 December

The first full run exposed two guide labels which had not followed the general
heading in Chinese, a LuaJIT open-local lifetime problem in the expression editor
and a version check which assumed a native number. The editor now stores its
changing references on a table and requires a callable native interface. The
older absence fixture now reads the real rig resolver. The hand fixture publishes
a physical actor identity, stage and body independently of the weapon's hand code.
All of its timing and pose assertions remain in force.

The local trial inherited disabled resting contractions and upright stumbling.
For distribution the owner selected On for both, alongside brief tension before
an ordinary fall. Only the two Life default values changed. The settings remain
independent and explicit player choices take precedence. The standalone EEER
source defaults still identify which older preferences should transfer. The
game measurements above predate this final change.

The physical-content and listening tests are separate. The joint test matrix
with the revised standalone add-on checks 96 ownership and availability cases.
Forty-eight use stock audio and the two writers own 24 each. The additional
720 checks distinguish contact decisions on separate limbs under partial
resource availability. The full 736-model fitting replay found no lost or
replaced automatic assignment, 1,997 new automatic assignments and 714
optional graphic assignments. All earlier eye limits were preserved.

## Older client adapters

[Decision 0618](../decisions/0618-native-life-capabilities.md) separates body
motion from editor availability. A shared version reader permits an older
adapter to enter stage three even if its version arrives as text. A client
without a mapping writer still has the supported style choices. The bundled
native and all recorded sounds are unchanged by this correction.

## Crowd priority

[Decision 0619](../decisions/0619-life-crowd-priority.md) covers repeat
observers and full budgets. The production observer loop now reaches all
20 actors in the spaced-hit regression. The projected audibility check
affects priority only. The new movement comparison protects the actor in
view against a competing distant landing or shot.

## A live change of limit

The ranking pass used to compare only distance when an active cap was
lowered. It now uses the same ordering as contact admission. A new focus
query runs only when the existing slots exceed the new limit and several
actors still compete. The synthetic check changes aim before each reduction.

## Return glances

An occasional failure in the ordinary social test led to separate queue
traces and a deterministic collision test. [Decision 0620](../decisions/0620-returned-gaze.md)
explains the resulting server-only correction. A hand gesture and return
look both remain visible. A manually controlled gaze still wins.

## Results from the isolated evaluation

28 December 2026 UTC. The product remained on `codex/alive-recovery` at
`033ca8f0663f6f461ae3dd4008edec0b2137ffd4`. The standalone version used
`codex/eeer-recovery` at `8d0ffdb107f1d9945d367d50b9f2cede38b6dfc4`.
The private build records contain the machine-specific hashes, actor
selections, shots and reproduction commands. Neither package includes the
optional updater. No publication or field installation was performed.

### Checked results

- The Release suite passed 64 native and 3,944 Python cases with seven
  recorded skips. One of those, the decision-index check, then passed in
  the checkout with the full references. The other skips needed optional
  symbols, external test data, historical update material or symbolic-link
  permission. No permission or protection setting changed.
- The Hotloader build passed 53 native tests. An independent comparison
  passed 80 native checks and 120 packaged Lua scenarios. The standalone
  suite passed 318 cases on the source and 318 on the extracted package.
  The separate contact tests covered 96 ownership and 720 mixed-resource
  decisions. Rebuilding the RTX archive reproduced all 2,698 payloads.
- Sixteen complete single-player functional runs produced 113 screenshots.
  The five expression choices reached the rendered character, including
  reinforcement on the second hit. Dance, held ending, interruption,
  delayed pose edits, scale restoration, manual resume and a Sandbox
  save across a different spawn default all passed. The three observed
  standalone versions preserved the separation between imported and
  ordinary actors. The oldest does not provide player steering.
- The short four-stage trial requested 20 and 14 seconds. The character's
  actual intervals were 27.125 and 14.150 seconds. A later contact after
  15.12 seconds of passive state reached the hands, lids and displaced
  air. The owner declined the extended run. No three-minute live result
  is claimed. The independent passive threshold, freeze, duplication,
  revival and physics-gun checks passed. All four observed live reductions
  from six active slots to one retained the aimed contact.
- The main two-player test passed 308 checks. Repeated rig binding passed
  318. The guest had no administrator rights. Supplemental missing and
  stale bank trials used a shared computer after the owner released the
  exclusive window. Their original exclusivity checks remain visible
  separately from the functional results. The 27 simulated combinations
  of the three current, older or absent archives passed 373 checks.

### Short timing comparison

At the owner's request the comparison stopped after two matched pairs at
1920 by 1080 in `gm_construct`. Each launch used the same 11 scenes and
120 Hz simulation, with frame generation off. The two pairs reverse the
order. One approved navigation process was present throughout and used
one core with no recorded graphics work. The original load monitor marked
the other process. These results are contextual. Neither of two incomplete
or busy high-resolution attempts contributes.

Across 87,765 intervals, the median with 20 characters changed from 12.32
to 12.45 ms. The largest median increase was about 0.38 ms during impacts
on passive bodies. Background CPU use also rose by 2.55 percentage points
in that scene. The slowest group-scene percentile reported here, p99, was
17.23 ms in the reference and 19.11 ms in the trial. No sampled interval
exceeded 33⅓ ms. A different map or frame-generation mode needs its own
measurement. The limited comparison cannot establish broad equivalence.

The [earlier scope and safety boundary](#local-delivery-only) still apply.
A future public package needs a separate release decision and follow-up on
the unchanged release-update component. Keep the private audio and test
artifacts outside Git.
