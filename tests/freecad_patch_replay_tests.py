#!/usr/bin/env python3
"""Fast controls for the FreeCAD patch replay's source and line-ending guards."""
import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import sys
import tarfile
import tempfile
import unittest
from unittest import mock

path = Path(__file__).resolve().parents[1] / 'tools/research/replay_freecad_import_patches.py'
spec = importlib.util.spec_from_file_location('freecad_replay', path)
replay = importlib.util.module_from_spec(spec)
spec.loader.exec_module(replay)
sys.path.insert(0, str(path.parent))
import apply_freecad_import_candidate as apply_candidate


@unittest.skipUnless(shutil.which('git'), 'git is required for patch replay')
class ReplayLineEndings(unittest.TestCase):
    def test_checkout_line_endings_are_checked_without_accepting_content_changes(self):
        source = b"one\ntwo\n"
        self.assertTrue(apply_candidate.checkout_matches_archive(source, source))
        self.assertTrue(apply_candidate.checkout_matches_archive(b"one\r\ntwo\r\n", source))
        self.assertFalse(apply_candidate.checkout_matches_archive(b"one\r\ntwo\n", source))
        self.assertFalse(apply_candidate.checkout_matches_archive(b"one\r\nother\r\n", source))
        self.assertFalse(apply_candidate.checkout_matches_archive(b"one\r\ntwo\r\n", b"one\r\ntwo\n"))

    def test_latest_candidate_includes_draft_postprocessor(self):
        commit = '477a7041803823a1fcae528133cb07ee5533b1b2'
        self.assertIn('src/Mod/Draft/importDXF.py', replay.files_for_commit(commit))
        self.assertNotIn('src/Mod/Draft/importDXF.py', replay.files_for_commit('older'))

    def test_historical_patch_count_stays_fixed_when_chain_grows(self):
        patches = tuple('patch-' + str(index) for index in range(21))
        with mock.patch.object(replay, 'PATCHES', patches), \
             mock.patch.object(replay, 'HISTORICAL_FIVE_FILE_ARCHIVES', {'historical'}):
            self.assertEqual(replay.patches_for_archive('historical', 'source'), patches[:20])
            self.assertEqual(replay.patches_for_archive('current', 'source'), patches)

    def test_same_commit_archives_keep_distinct_candidate_profiles(self):
        with tempfile.TemporaryDirectory(prefix='freecad-profile-test-') as temp:
            root = Path(temp)
            commit = 'synthetic'
            base = 'src/test.h'
            draft = 'src/draft.py'
            hashes = []
            archives = []
            for name, include_draft in (('historical', False), ('current', True)):
                archive = root / (name + '.tar.gz')
                with tarfile.open(archive, 'w:gz') as stream:
                    records = [(base, b'old\nkeep\n')]
                    if include_draft:
                        records.append((draft, b'old draft\n'))
                    for relative, data in records:
                        member = tarfile.TarInfo(f'FreeCAD-{commit}/{relative}')
                        member.size = len(data)
                        stream.addfile(member, io.BytesIO(data))
                archives.append(archive)
                hashes.append(hashlib.sha256(archive.read_bytes()).hexdigest())
            patches = root / 'patches'
            patches.mkdir()
            (patches / 'base.patch').write_text(
                'diff --git a/src/test.h b/src/test.h\n'
                '--- a/src/test.h\n+++ b/src/test.h\n'
                '@@ -1,2 +1,2 @@\n-old\n+new\n keep\n')
            (patches / 'draft.patch').write_text(
                'diff --git a/src/draft.py b/src/draft.py\n'
                '--- a/src/draft.py\n+++ b/src/draft.py\n'
                '@@ -1 +1 @@\n-old draft\n+new draft\n')
            with mock.patch.object(replay, 'ARCHIVES', dict.fromkeys(hashes, commit)), \
                 mock.patch.object(replay, 'FILES', (base,)), \
                 mock.patch.object(replay, 'EXTRA_FILES', {commit: (draft,)}), \
                 mock.patch.object(replay, 'PATCHES', ('base.patch',)), \
                 mock.patch.object(replay, 'EXTRA_PATCHES', {commit: ('draft.patch',)}), \
                 mock.patch.object(replay, 'HISTORICAL_FIVE_FILE_ARCHIVES', {hashes[0]}):
                for index, archive in enumerate(archives):
                    output = root / ('output' + str(index))
                    output.mkdir()
                    args = ['replay', '--source-archive', str(archive), '--output-dir', str(output),
                            '--patch-dir', str(patches)]
                    captured = io.StringIO()
                    with mock.patch.object(sys, 'argv', args), contextlib.redirect_stdout(captured):
                        replay.main()
                    result = json.loads(captured.getvalue())
                    self.assertEqual(result['patchCount'], index + 1)
                    self.assertEqual(result['candidateProfile'],
                                     'historical-five-file-20-patch' if index == 0
                                     else 'source-specific-current-chain')
                    self.assertEqual(set(result['outputSha256']), {base} if index == 0 else {base, draft})
                    self.assertEqual((output / base).read_bytes(), b'new\nkeep\n')
                    if index:
                        self.assertEqual((output / draft).read_bytes(), b'new draft\n')
                    else:
                        self.assertFalse((output / draft).exists())
                # Without the explicit historical profile, the same incomplete
                # archive must fail rather than masquerade as a current replay.
                missing_output = root / 'missing-output'
                missing_output.mkdir()
                args = ['replay', '--source-archive', str(archives[0]), '--output-dir', str(missing_output),
                        '--patch-dir', str(patches)]
                with mock.patch.object(replay, 'HISTORICAL_FIVE_FILE_ARCHIVES', set()), \
                     mock.patch.object(sys, 'argv', args), contextlib.redirect_stdout(io.StringIO()):
                    with self.assertRaisesRegex(ValueError, 'source archive lacks required candidate file'):
                        replay.main()
                self.assertFalse(any(missing_output.iterdir()))

    def run_replay(self, data, preserve, expected_error=None):
        with tempfile.TemporaryDirectory(prefix='freecad-replay-test-') as temp:
            root = Path(temp)
            archive = root / 'source.tar.gz'
            commit = 'synthetic'
            relative = 'src/test.h'
            with tarfile.open(archive, 'w:gz') as stream:
                member = tarfile.TarInfo(f'FreeCAD-{commit}/{relative}')
                member.size = len(data)
                stream.addfile(member, io.BytesIO(data))
            digest = hashlib.sha256(archive.read_bytes()).hexdigest()
            patches = root / 'patches'
            patches.mkdir()
            (patches / 'change.patch').write_text(
                'diff --git a/src/test.h b/src/test.h\n'
                '--- a/src/test.h\n+++ b/src/test.h\n'
                '@@ -1,2 +1,2 @@\n-old\n+new\n keep\n')
            output = root / 'output'
            output.mkdir()
            args = ['replay', '--source-archive', str(archive), '--output-dir', str(output),
                    '--patch-dir', str(patches)]
            with mock.patch.object(replay, 'ARCHIVES', {digest: commit}), \
                 mock.patch.object(replay, 'FILES', (relative,)), \
                 mock.patch.object(replay, 'PATCHES', ('change.patch',)), \
                 mock.patch.object(replay, 'PRESERVE_NEWLINES', {commit} if preserve else set()), \
                 mock.patch.object(sys, 'argv', args), contextlib.redirect_stdout(io.StringIO()):
                if expected_error:
                    with self.assertRaisesRegex(ValueError, expected_error):
                        replay.main()
                    self.assertFalse(any(output.iterdir()))
                    return None
                replay.main()
            return (output / relative).read_bytes()

    def test_crlf_and_lf_sources_preserve_their_endings(self):
        self.assertEqual(self.run_replay(b'old\r\nkeep\r\n', True), b'new\r\nkeep\r\n')
        self.assertEqual(self.run_replay(b'old\nkeep\n', True), b'new\nkeep\n')

    def test_mixed_source_endings_refused_before_publication(self):
        self.run_replay(b'old\r\nkeep\n', True, 'mixed source line endings')

    def test_legacy_baseline_retains_previous_normalization(self):
        self.assertEqual(self.run_replay(b'old\r\nkeep\r\n', False), b'new\nkeep\n')


if __name__ == '__main__':
    unittest.main()
