"""Tests for skills/workshop-content-pack/scripts/pack_publish.py (ADR 0657): a pack's create and update go through
publish_workshop.run_gmpublish, so a stale Steam ActiveProcess pid is passed by the reviewed publisher copy and
nothing of Steam's is written. gmpublish is never run: subprocess.run is replaced, the reviewed bytes are synthetic."""
import contextlib
import hashlib
import io
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parents[1]
REPO = TOOLS.parent
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(REPO / 'skills' / 'workshop-content-pack' / 'scripts'))
import publish_workshop as pub  # noqa: E402
import pack_publish  # noqa: E402

SCRATCH = REPO / 'out' / 'tmp'
STALE = 'Publisher\r\nError:\r\n\r\n' + pub.COMPAT_PREFLIGHT_ERROR.replace('\n', '\r\n')
CREATED = ('Requesting a new Workshop Item ID...\r\nSuccess! Your new item ID is 3866000001!\r\nSuccess!\r\n'
           'Your new addon is currently marked as hidden, add some pictures and a description, then make it public!')


class PackPublishTests(unittest.TestCase):
    def setUp(self):
        SCRATCH.mkdir(parents=True, exist_ok=True)
        self.root = Path(tempfile.mkdtemp(prefix='test-pack-publish-', dir=SCRATCH))
        self.game = self.root / 'game'
        self.tool = self.game / 'bin' / 'win64' / 'gmpublish.exe'
        self.tool.parent.mkdir(parents=True)
        data = bytearray(pub.COMPAT_PREFLIGHT_OFFSET + len(pub.COMPAT_PREFLIGHT_BYTES) + 32)
        data[:2] = b'MZ'
        data[pub.COMPAT_PREFLIGHT_OFFSET:pub.COMPAT_PREFLIGHT_OFFSET + len(pub.COMPAT_PREFLIGHT_BYTES)] = pub.COMPAT_PREFLIGHT_BYTES
        self.original = bytes(data)
        self.tool.write_bytes(self.original)
        self.api = self.tool.with_name('steam_api64.dll')
        self.dependency = b'MZ synthetic Steam API dependency'
        self.api.write_bytes(self.dependency)
        self.gma = self.root / 'pack.gma'
        self.gma.write_bytes(b'GMAD')
        self.icon = self.root / 'icon.jpg'
        self.icon.write_bytes(b'\xff\xd8\xff')
        self.log = self.root / 'build' / 'gmpublish.log'
        self.patches = [mock.patch.object(pub, 'REPO', self.root),
                        mock.patch.object(pub, 'COMPAT_PUBLISHER_SHA256', hashlib.sha256(self.original).hexdigest()),
                        mock.patch.object(pub, 'COMPAT_STEAM_API_SHA256', hashlib.sha256(self.dependency).hexdigest()),
                        mock.patch.object(pub, 'steam_running', return_value=True),
                        mock.patch.object(pack_publish, 'gmpublish_path', return_value=self.tool)]
        for patch in self.patches:
            patch.start()

    def tearDown(self):
        for patch in reversed(self.patches):
            patch.stop()
        shutil.rmtree(self.root, ignore_errors=True)

    @staticmethod
    def done(output, returncode=0):
        return subprocess.CompletedProcess([], returncode, stdout=output, stderr='')

    def main(self, *argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = pack_publish.main(list(argv))
        return code, out.getvalue()

    def test_create_passes_a_stale_pid_with_the_reviewed_copy_and_writes_nothing_of_steams(self):
        commands = []

        def run(command, **kwargs):
            commands.append(list(command))
            self.assertEqual(kwargs['cwd'], self.game)
            return self.done(STALE) if len(commands) == 1 else self.done(CREATED)

        with mock.patch.object(pub.subprocess, 'run', side_effect=run), \
                mock.patch.object(pub, 'steam_api_ready', return_value=True):
            code, out = self.main('create', '--gma', str(self.gma), '--icon', str(self.icon), '--log', str(self.log))
        self.assertEqual(code, 0, out)
        self.assertEqual(commands[0][0], str(self.tool))
        self.assertTrue(Path(commands[1][0]).is_relative_to(self.root / 'out' / 'tmp'))
        self.assertEqual(commands[0][1:], ['create', '-addon', str(self.gma.resolve()), '-icon', str(self.icon.resolve())])
        self.assertEqual(commands[0][1:], commands[1][1:])
        self.assertIn('created item 3866000001', out)
        self.assertIn('marked as hidden', out)
        self.assertIn('reviewed publisher copy was used', out)
        self.assertIn('Your new item ID is 3866000001', self.log.read_text(encoding='utf-8'))
        self.assertEqual(self.tool.read_bytes(), self.original)
        self.assertEqual(self.api.read_bytes(), self.dependency)

    def test_update_passes_id_archive_icon_and_note_in_order(self):
        with mock.patch.object(pub.subprocess, 'run', return_value=self.done('Success!')) as run, \
                mock.patch.object(pub, 'steam_api_ready') as probe:
            code, out = self.main('update', '--id', '42', '--gma', str(self.gma), '--icon', str(self.icon),
                                  '--changes', '1.1: new lights', '--log', str(self.log))
        self.assertEqual(code, 0, out)
        probe.assert_not_called()
        self.assertEqual(run.call_args.args[0][1:], ['update', '-id', '42', '-addon', str(self.gma.resolve()),
                                                     '-icon', str(self.icon.resolve()), '-changes', '1.1: new lights'])
        self.assertIn('updated item 42', out)

    def test_a_refused_fallback_uploads_nothing_and_fails(self):
        with mock.patch.object(pub.subprocess, 'run', return_value=self.done(STALE)) as run, \
                mock.patch.object(pub, 'steam_api_ready', return_value=False):
            code, out = self.main('create', '--gma', str(self.gma), '--icon', str(self.icon), '--log', str(self.log))
        self.assertEqual(code, 1, out)
        self.assertEqual(run.call_count, 1)
        self.assertIn('refused', self.log.read_text(encoding='utf-8'))
        self.assertIn('nothing uploaded', out)

    def test_a_failed_upload_is_not_reported_as_success(self):
        with mock.patch.object(pub.subprocess, 'run', return_value=self.done('Error: Access denied', 1)):
            code, out = self.main('create', '--gma', str(self.gma), '--icon', str(self.icon), '--log', str(self.log))
        self.assertEqual(code, 1, out)
        self.assertIn('gmpublish failed (exit 1)', out)

    def test_bad_command_lines_and_a_closed_steam_run_no_gmpublish(self):
        with mock.patch.object(pub.subprocess, 'run') as run:
            self.assertEqual(self.main('update', '--id', '42', '--gma', str(self.gma),
                                       '--changes', 'a "quoted" note', '--log', str(self.log))[0], 2)
            self.assertEqual(self.main('update', '--id', 'abc', '--gma', str(self.gma),
                                       '--changes', 'note', '--log', str(self.log))[0], 2)
            self.assertEqual(self.main('create', '--gma', str(self.root / 'missing.gma'), '--icon', str(self.icon),
                                       '--log', str(self.log))[0], 2)
            with mock.patch.object(pub, 'steam_running', return_value=False):
                code, out = self.main('create', '--gma', str(self.gma), '--icon', str(self.icon),
                                      '--log', str(self.log))
            self.assertEqual(code, 1)
            self.assertIn('Steam is not running', out)
        run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
