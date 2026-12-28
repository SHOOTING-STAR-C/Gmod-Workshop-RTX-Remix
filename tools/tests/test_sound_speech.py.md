# Nonverbal sound bank checks

Run `python -B tools/tests/test_sound_speech.py` from the project root, or run the normal suite.

The test compares `tools/sound/clips.json` to the audited set of five bank hashes and a second digest
of all approved voice sample hashes and durations. It verifies contiguous take indices under the new
voice path, the minimum same-actor alternatives per injury and fall, two voiced exertion takes, four coughs and
the shared quiet breaths. A bit mask over the sorted cries catalogue selects the 887 admitted original
clips. Their identity digest includes the four previously shortened clips whose restored durations
are also checked separately. The package builder checks the real archive bytes against this index.

An intentional bank change requires a new listening review before replacing the expected hashes or
membership mask. These checks validate the reviewed files. They cannot classify unfamiliar speech.
No private recordings are needed to run the test. It reads tracked inputs only and writes no data.
Exit code 0 means all checks passed. A nonzero result names the failed check.
