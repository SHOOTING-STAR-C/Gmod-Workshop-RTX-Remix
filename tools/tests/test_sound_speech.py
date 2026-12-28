"""The package has only the reviewed nonverbal takes, at the reviewed lengths and with stable lookup paths."""
import hashlib
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
SOUND = ROOT / 'tools/sound'
PACK = ROOT / 'packages/sounds/nlsounds/lua/nlsounds'
VOICE = 'sound/nlsounds/v2/'
# A changed roster requires another review of the physical takes. These hashes contain no audio.
REVIEWED = {
    'cries': '280a9a5637bc0095dfdc9e15f4b067e53ceada2b7f940be4511a40480589f38b',
    'women': 'c1f8f3538622851f3f9afb066479a06f5d00950d95a8bbcc834d5b127ac55e43',
    'men': 'ad8706a1c00acc70ed06517a3131f2f26c947e9f413c28ea3b39b229c393a06e',
    'bodies': '83b23d85aa0d51fdf1eada58c600dfecbcbc87b01ac4eaee0d8da4ab90a06cc1',
    'things': '00fd156b2fe322ac9c7d11a12d33e2e62331dbe86d17dd10f32d56d9666f26ab',
}
ORIGINALS = '8711630ec0463f46dcc9899095c37bf44232d6b797f9216f493e14849e1b8e52'
ALL_TAKES = '9155043769e944fbeedd044932c158f51336b63f00c788bb16038489710f6705'
RESTORED = {
    '2b4607348d48ea21': 81618,
    '64803a901b2c294c': 82644,
    'ad5aa83077f39702': 85312,
    'd30272844aa09e4b': 84174,
}


class NonverbalBankTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.banks = json.loads((SOUND / 'clips.json').read_text(encoding='utf-8'))
        cls.data = json.loads((SOUND / 'voices.json').read_text(encoding='utf-8'))
        cls.voices = {p: row for name in ('cries', 'women', 'men') for p, row in cls.banks[name]['clips'].items()}

    def test_only_the_auditioned_recordings_and_no_spoken_library(self):
        self.assertEqual(set(self.banks), set(REVIEWED))
        self.assertEqual({k: v['sha256'] for k, v in self.banks.items()}, REVIEWED)
        self.assertNotIn('speech', self.data)
        self.assertNotIn('speechGroups', self.data)
        self.assertNotIn('dialogue', self.data['kinds'])
        self.assertTrue(all(p.startswith(VOICE) for p in self.voices))
        filters = ('dialogue', 'speech', 'words', 'phrases')
        self.assertFalse([p for p in self.voices if any(f in p for f in filters)])
        takes = sorted((v[2], v[0]) for v in self.voices.values())
        self.assertEqual(len(takes), len({h for h, ms in takes}))
        listing = ''.join(f'{h} {ms}\n' for h, ms in takes)
        self.assertEqual(hashlib.sha256(listing.encode()).hexdigest(), ALL_TAKES)

    def test_every_nonverbal_original_is_present_at_full_length(self):
        # This index selects the exact admitted subset. Paths may move when another take is added.
        mask = int(
            '3ffffff8ffffffffffff278ffff13cfffff83f9ffffff07fff7ff89e7ffff87ffefffc7fffffffff'
            'ffff93dffff07e7ffff01fdfeffc1fdffffe09efffffc238fff87fdfffffe0fdfffffc1fdfffff04'
            'e7ffff0fcffffffc1fbffffe09e7fffe1ffffffc13fffbffc7fffffffffff9fdffffc1f9ffffc1fb'
            'ffffe0ff3fffffe01fffffffffff', 16)
        clips = self.banks['cries']['clips']
        old = {clips[name][2] for i, name in enumerate(sorted(clips)) if mask & (1 << i)}
        self.assertEqual(len(old), 887)
        bank = {row[2]: row[0] for row in self.banks['cries']['clips'].values()}
        self.assertTrue(old.issubset(bank))
        self.assertEqual(hashlib.sha256(('\n'.join(sorted(old)) + '\n').encode()).hexdigest(), ORIGINALS)
        for key, frames in RESTORED.items():
            self.assertEqual(bank[key], round(frames / 44100 * 1000))
            self.assertGreater(bank[key], 1800)

    def test_no_stale_path_or_skipped_take(self):
        entries = {v['id'] for v in self.data['list']}
        self.assertEqual(len(entries), 40)
        self.assertIn('v2/', (PACK / 'pick.lua').read_text(encoding='utf-8'))
        ids = {}
        for path in self.voices:
            match = re.fullmatch(VOICE + r'([a-z0-9]+)/([a-z0-9]+)_(\d+)\.wav', path)
            self.assertIsNotNone(match, path)
            who, moment, number = match.groups()
            self.assertIn(who, entries | {'airf', 'airm'})
            self.assertIn(moment, self.data['kinds'])
            ids.setdefault((who, moment), set()).add(int(number))
        for key, seq in ids.items():
            self.assertEqual(seq, set(range(1, len(seq) + 1)), key)
        for who in entries:
            for moment, needed in {'hurt1': 8, 'hurt2': 8, 'hurt3': 5, 'hurt4': 3, 'drop': 3, 'winded': 2, 'cough': 4}.items():
                self.assertGreaterEqual(len(ids.get((who, moment), ())), needed, (who, moment))
        for who in ('airf', 'airm'):
            self.assertGreaterEqual(len(ids[who, 'tired']), 8)
            for cue in ('in1', 'out1'):
                self.assertGreaterEqual(len(ids[who, cue]), 8)
                self.assertEqual(self.data['kinds'][cue], {'kind': 'breath', 'level': 54, 'gain': .09})


if __name__ == '__main__':
    unittest.main()
