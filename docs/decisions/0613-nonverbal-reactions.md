# 0613. Nonverbal character reactions with quiet breathing and reliable NPC speech

27 December 2026 UTC · Local evaluation · Package only

## What the player asked for

Keep breathing quiet and let injury, fear, surprise, strain and social reactions have their own
levels and variety. The latest instruction for this evaluation is to leave spoken recordings out.
Ordinary game dialogue and player speech must remain available.

## Decision

Ship nonverbal performances only in the custom reaction banks. Keep previously recorded sentences,
word-like responses and provisional cuts in the private source archive. There is no separate dialogue
download, caption file or dead speech selector. The stock game voice policy remains independent.
A nonverbal bank uses the `nlsounds/v2/` path so a previously mounted archive cannot supply a
spoken performance under a reassigned number. The body, water and glass archives keep their
paths. Per-map caching, first-use preparation and the 44.1 kHz ADPCM archives remain in use.

Keep a whole performance, including its final exhale, where a previous duration rule removed it.
When a file contains several performances, split at their actual boundaries. Keep pitch and mouth
duration tied to the same playback clock. An interrupted, silenced or ended voice must release the
corresponding track. A failed or muted replacement cannot displace a voice already playing.

The [close breathing rules](0569-breath-is-heard-close-by-only.md) stay in force. The 45 percent
master still controls one nearby breather. The separate resting and exertion multipliers start at
unity. A rested character does not pant in first person. The listener can choose expressive levels
for other sounds or restore the previous mix. Voiced exertion is for conscious effort. It is
independent of the unvoiced breathing strokes.

## Stock voices and listeners

This revises the blanket suppression described in [0539](0539-imported-characters-are-heard.md).
Keep ordinary lines by default. The host can select a different policy for recognized pain and
speech. Never substitute an unknown line. A replacement needs a recognizable original, a willing
actor and suitable local resources. Preserve the original for guests without the bank. An eligible
replacement uses a checked local sound channel. Restore the original if playback fails. Player voice
chat and ordinary speech still use their own lip drivers.

This also revises the source selection in [0538](0538-the-packages-sounds-are-a-part-of-their-own.md).
Count a take once, by its source and interval. Distinguish alternate performances from the set of
published paths. Validate the bank probes and index alongside the packed bytes. The recordings and
review samples remain outside Git.

## Verification

The [voice regression cases](../../tools/tests/test_voice_recovery.py.md) exercise the live adapter,
who is allowed to speak, independent listeners, the available channel budget, failed starts and lip
timing. [The bank checks](../../tools/tests/test_sound_speech.py.md) preserve the reviewed nonverbal
roster and complete takes. A dispatch log establishes a request. The listening check also records
the game's own mix to confirm the performance survives playback.

## Listener choices

One person's quiet player reactions used to be withheld on the server even from a
second nearby player. Deliver eligible events and let each listener choose none,
other players, self or everyone. The default is other players. A change stops
excluded reactions locally. Breathing, injury, startle and chat remain independent.
Reassigning a player mid-conversation or turning lips back on resumes the current
talker without polling idle players.

Keep the normal channel count at five. A live reduction retains the most relevant
voices and reclaims stale channels. Remember the last physical recording for each
active actor so a shared take cannot follow itself under another role when there
is another available choice. The ordinary per-role rotation remains in place.

## Physical sounds

The body adapter must follow the same owner as the facial and movement layers.
A change of group can hand back an existing body. Retire a contact's previous
owner and any continuing slide, then attach only the current one. Keep the
ordinary sound when a joining listener lacks the body bank. A scrape is claimed
only for an active replacement slide. Do not match the path of an unrelated
effect just because it contains a stock filename. Footsteps with no usable
replacement keep the game's sound.

A pending voice and the game's own pain sound can represent one injury. Transfer
only that actor's exact reservation to the sound offer. Preserve the contact,
hand, direction, air and stage fields. A failed offer must leave the original
voice and mouth movement available without another delayed cry.
