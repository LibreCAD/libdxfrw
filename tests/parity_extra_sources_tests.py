#!/usr/bin/env python3
"""Fail-closed tests for reviewed standalone-only source dispositions."""
import copy
import hashlib
import json
from pathlib import Path
import sys
import subprocess
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import check_import_scope
import extract_parity_source_routes
from parity_extra_sources import git_blob, git_source_verifier


class ExtraSourceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.base = b"// target\n"
        self.extra = b"// reviewed extra\n"
        self.path = "src/intern/reviewed.h"
        self.evidence_path = "docs/research/family.json"
        self.family = "DXF transport"
        self.target = "a" * 40
        self.put("src/base.cpp", self.base)
        self.put(self.path, self.extra)
        subprocess.run(["git", "-C", str(self.root), "init", "-q"], check=True)
        subprocess.run(["git", "-C", str(self.root), "add", "src"], check=True)
        subprocess.run(["git", "-C", str(self.root), "-c", "user.name=Test", "-c",
                        "user.email=test@example.invalid", "-c", "commit.gpgsign=false",
                        "commit", "-qm", "reviewed source"], check=True)
        self.proof_commit = subprocess.check_output(
            ["git", "-C", str(self.root), "rev-parse", "HEAD"]).decode().strip()
        self.locked_text = ("# path|mode|blob|classification\n"
            "libraries/libdxfrw/src/base.cpp|100644|" + git_blob(self.base) + "|source\n").encode()
        self.manifest_hash = hashlib.sha256(self.locked_text).hexdigest()
        self.put("metadata/libdxfrw-target-source-manifest.txt", self.locked_text)
        self.lock = {"libreCAD": {"commit": self.target},
                     "manifest": {"sha256": self.manifest_hash, "entries": 1,
                                  "path": "metadata/libdxfrw-target-source-manifest.txt"}}
        self.manifest = {"schema": "libdxfrw-target-source-manifest-v1", "targetCommit": self.target,
                         "entries": [{"path": "libraries/libdxfrw/src/base.cpp",
                                      "blob": git_blob(self.base), "mode": "100644"}]}
        self.record = {"path": self.path, "mode": "100644", "blob": git_blob(self.extra),
                       "sha256": hashlib.sha256(self.extra).hexdigest(),
                       "family": self.family, "evidence": self.evidence_path}
        self.evidence = {"schema": 1, "kind": "parity-source-family-review",
                         "candidateCommit": self.proof_commit, "targetCommit": self.target,
                         "targetManifestSha256": self.manifest_hash, "family": self.family,
                         "standaloneExtras": [{"path": self.path, "candidateMode": "100644",
                             "candidateBlob": self.record["blob"],
                             "candidateSha256": self.record["sha256"],
                             "lockedTargetBlob": None, "classification": "bounded transport"}]}
        self.allowlist = {"schema": 1, "allowedPaths": [], "entries": [],
                          "standaloneOnly": [copy.deepcopy(self.record)]}
        self.write_metadata()

    def tearDown(self):
        self.temp.cleanup()

    def put(self, name, data):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def write_metadata(self):
        for name, document in (("metadata/libdxfrw-target-lock.json", self.lock),
                               ("metadata/libdxfrw-target-source-manifest.json", self.manifest),
                               ("metadata/adaptation-allowlist.json", self.allowlist),
                               (self.evidence_path, self.evidence)):
            self.put(name, (json.dumps(document) + "\n").encode())

    def check_import(self):
        check_import_scope.check(self.root,
            self.root / "metadata/libdxfrw-target-source-manifest.json",
            self.root / "metadata/adaptation-allowlist.json")

    def check_routes(self):
        return extract_parity_source_routes.load_standalone_tree(self.root, {"src/base.cpp"})

    def assert_rejected(self):
        with self.assertRaises((ValueError, OSError)):
            self.check_import()
        with self.assertRaises((extract_parity_source_routes.RouteError, ValueError, OSError)):
            self.check_routes()

    def test_exact_reviewed_source_is_accepted(self):
        self.check_import()
        self.assertIn(self.path, self.check_routes().files)

    def test_stale_blob_and_mode_fail_closed(self):
        self.put(self.path, b"changed\n")
        self.assert_rejected()
        self.put(self.path, self.extra)
        (self.root / self.path).chmod(0o755)
        if not ((self.root / self.path).stat().st_mode & 0o111):
            self.skipTest("filesystem does not expose executable mode")
        self.assert_rejected()

    def test_wrong_family_or_evidence_fail_closed(self):
        for mutation in ("family", "evidence", "source", "target", "extra_field", "commit"):
            with self.subTest(mutation=mutation):
                self.allowlist = {"schema": 1, "allowedPaths": [], "entries": [],
                                  "standaloneOnly": [copy.deepcopy(self.record)]}
                self.evidence["targetCommit"] = self.target
                self.evidence["candidateCommit"] = self.proof_commit
                self.evidence["standaloneExtras"][0]["candidateSha256"] = self.record["sha256"]
                if mutation == "family": self.allowlist["standaloneOnly"][0]["family"] = "unreviewed"
                if mutation == "evidence": self.allowlist["standaloneOnly"][0]["evidence"] = "docs/research/missing.json"
                if mutation == "source": self.evidence["standaloneExtras"][0]["candidateSha256"] = "0" * 64
                if mutation == "target": self.evidence["targetCommit"] = "d" * 40
                if mutation == "extra_field": self.allowlist["standaloneOnly"][0]["unreviewed"] = True
                if mutation == "commit": self.evidence["candidateCommit"] = "0" * 40
                self.write_metadata()
                self.assert_rejected()

    def test_unlisted_and_prefix_bypasses_fail_closed(self):
        self.put("src/intern/rogue.h", b"not reviewed\n")
        self.assert_rejected()
        for path in ("src/intern/", "src/intern/rogue.h"):
            self.allowlist["allowedPaths"] = [path]
            self.write_metadata()
            self.assert_rejected()

    def test_invalid_or_duplicate_paths_fail_closed(self):
        for path in ("src/intern/../reviewed.h", "src/intern/", "src/../other.h"):
            with self.subTest(path=path):
                self.allowlist["standaloneOnly"][0]["path"] = path
                self.write_metadata()
                self.assert_rejected()
        self.allowlist["standaloneOnly"] = [copy.deepcopy(self.record), copy.deepcopy(self.record)]
        self.write_metadata()
        self.assert_rejected()

    def test_json_target_manifest_cannot_omit_locked_paths(self):
        self.manifest["entries"] = []
        self.write_metadata()
        with self.assertRaises(ValueError):
            self.check_import()

    def test_empty_review_list_cannot_spoof_target_manifest(self):
        self.allowlist["standaloneOnly"] = []
        self.manifest["entries"].append({"path": "libraries/libdxfrw/" + self.path,
                                         "mode": "100644", "blob": git_blob(self.extra)})
        self.write_metadata()
        with self.assertRaises(ValueError):
            self.check_import()

    def test_unrelated_real_evidence_commit_is_rejected(self):
        tree = subprocess.check_output(["git", "-C", str(self.root), "rev-parse", "HEAD^{tree}"]).decode().strip()
        other = subprocess.check_output(["git", "-C", str(self.root), "-c", "user.name=Test", "-c",
            "user.email=test@example.invalid", "commit-tree", tree], input=b"unrelated\n").decode().strip()
        self.evidence["candidateCommit"] = other
        self.write_metadata()
        self.assert_rejected()

    def test_source_symlink_directory_fails_closed(self):
        path = self.root / "src/intern/link"
        try:
            path.symlink_to(self.root / "src", target_is_directory=True)
        except OSError as exc:
            self.skipTest("symlink unavailable: " + str(exc))
        self.assert_rejected()

    def test_unrecognized_source_extensions_fail_closed(self):
        for extension in (".c", ".cc", ".hpp", ".inc", ".s", ".txt"):
            path = "src/intern/unclassified" + extension
            self.put(path, b"unreviewed\n")
            with self.subTest(extension=extension):
                self.assert_rejected()
            (self.root / path).unlink()

    def test_archive_nested_in_checkout_cannot_borrow_parent_history(self):
        with tempfile.TemporaryDirectory(dir=self.root) as archive:
            verify = git_source_verifier(Path(archive), "HEAD")
            with self.assertRaisesRegex(ValueError, "Git checkout and ancestor history required"):
                verify(self.proof_commit, self.path, "100644", self.record["blob"])

    def test_indexed_gitlink_fails_closed(self):
        subprocess.run(["git", "-C", str(self.root), "update-index", "--add", "--cacheinfo",
                        "160000," + self.proof_commit + ",src/vendor"], check=True)
        self.assert_rejected()

    def test_evidence_must_be_regular_file(self):
        target = self.root / self.evidence_path
        contents = target.read_bytes()
        target.unlink()
        self.put("docs/research/real.json", contents)
        try:
            target.symlink_to("real.json")
        except OSError as exc:
            self.skipTest("symlink unavailable: " + str(exc))
        self.assert_rejected()


if __name__ == "__main__":
    unittest.main()
