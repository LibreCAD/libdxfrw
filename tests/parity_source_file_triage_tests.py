#!/usr/bin/env python3
"""Fast, isolated tests for the read-only parity source-file triage."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "tools/research/triage_parity_source_files.py"


def run(repo, *args, input_data=None):
    return subprocess.run(["git", "-C", str(repo), *args], input=input_data,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True).stdout


class TriageTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.repo = Path(self.temp.name)
        run(self.repo, "init", "-q")
        (self.repo / "src/intern").mkdir(parents=True)
        (self.repo / "metadata").mkdir()

    def tearDown(self):
        self.temp.cleanup()

    def put(self, name, data):
        path = self.repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def oid(self, content):
        return run(self.repo, "hash-object", "--stdin", input_data=content).decode().strip()

    def commit(self):
        run(self.repo, "add", "-A")
        run(self.repo, "-c", "user.name=Test", "-c", "user.email=test@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "synthetic input")
        return run(self.repo, "rev-parse", "HEAD").decode().strip()

    def invoke(self):
        return subprocess.run([sys.executable, "-B", str(SCRIPT), "--root", str(self.repo)],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)

    def seed(self):
        base = {
            "src/drw_entities.cpp": b"entities before\n",
            "src/intern/dwg_material_wire.h": b"material before\n",
            "src/intern/dwgbuffer.cpp": b"buffer before\n",
            "src/intern/unchanged.h": b"unchanged\n",
            "src/intern/deleted.h": b"deleted\n",
        }
        changed = {
            "src/drw_entities.cpp": b"entities after\n",
            "src/intern/dwg_material_wire.h": b"material after\n",
            "src/intern/dwgbuffer.cpp": b"buffer after\n",
            "src/intern/unchanged.h": base["src/intern/unchanged.h"],
            "src/intern/dxf_table_helper.h": b"table extra\n",
            "src/intern/mystery.h": b"unknown extra\n",
            "src/intern/approved.h": b"listed extra\n",
        }
        manifest = "# path|mode|blob|classification\n" + "".join(
            "libraries/libdxfrw/%s|100644|%s|source\n" % (path, self.oid(data))
            for path, data in sorted(base.items()))
        manifest_data = manifest.encode()
        self.put("metadata/libdxfrw-target-source-manifest.txt", manifest_data)
        self.put("metadata/libdxfrw-target-lock.json", json.dumps({
            "schema": 1, "libreCAD": {"commit": "f" * 40, "sourceRoot": "libraries/libdxfrw/src",
                                      "repository": "example:LibreCAD.git"},
            "manifest": {"entries": len(base), "path": "metadata/libdxfrw-target-source-manifest.txt",
                         "sha256": hashlib.sha256(manifest_data).hexdigest()}}).encode())
        self.put("metadata/adaptation-allowlist.json", json.dumps({
            "schema": 1, "allowedPaths": [], "entries": [
                {"path": "src/intern/dwg_material_wire.h", "targetBlob": self.oid(base["src/intern/dwg_material_wire.h"]),
                 "adaptedSha256": hashlib.sha256(changed["src/intern/dwg_material_wire.h"]).hexdigest(), "reason": "reviewed material adaptation"},
                {"path": "src/intern/dwgbuffer.cpp", "targetBlob": self.oid(base["src/intern/dwgbuffer.cpp"]),
                 "adaptedSha256": "0" * 64, "reason": "stale"}]}).encode())
        for path, data in changed.items():
            self.put(path, data)
        return self.commit()

    def test_classification_and_committed_inputs(self):
        commit = self.seed()
        self.put("src/intern/untracked.dwg", b"not a permitted source input")
        self.put("src/intern/untracked_material.h", b"untracked\n")
        self.put("src/intern/dwg_material_wire.h", b"dirty worktree content\n")
        first = self.invoke()
        self.assertEqual(first.returncode, 0, first.stderr.decode())
        second = self.invoke()
        self.assertEqual(first.stdout, second.stdout)
        value = json.loads(first.stdout)
        self.assertEqual(value["candidateCommit"], commit)
        rows = {row["path"]: row for row in value["entries"]}
        self.assertEqual(rows["src/drw_entities.cpp"]["status"], "changed_missing_adaptation")
        self.assertEqual(rows["src/intern/dwg_material_wire.h"]["status"], "changed_matching_adaptation")
        self.assertEqual(rows["src/intern/dwgbuffer.cpp"]["status"], "changed_stale_adaptation")
        self.assertEqual(rows["src/intern/deleted.h"]["status"], "target_missing_from_candidate")
        self.assertEqual(rows["src/intern/approved.h"]["status"], "extra_unreviewed")
        self.assertEqual(rows["src/intern/dxf_table_helper.h"]["status"], "extra_unreviewed")
        self.assertIn("tables-and-fields", rows["src/intern/dxf_table_helper.h"]["familyHints"])
        self.assertEqual(rows["src/intern/mystery.h"]["familyHints"], ["unclassified"])
        self.assertNotIn("src/intern/untracked_material.h", rows)
        self.assertEqual(value["counts"]["issueRows"], 6)

    def test_lock_mismatch_fails_closed(self):
        self.seed()
        lock_path = self.repo / "metadata/libdxfrw-target-lock.json"
        lock = json.loads(lock_path.read_text())
        lock["manifest"]["sha256"] = "0" * 64
        lock_path.write_text(json.dumps(lock))
        self.commit()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"manifest SHA-256 disagrees", result.stderr)
        self.assertFalse(result.stdout)
        lock["manifest"]["sha256"] = hashlib.sha256(
            (self.repo / "metadata/libdxfrw-target-source-manifest.txt").read_bytes()).hexdigest()
        lock["libreCAD"]["repository"] = " "
        lock_path.write_text(json.dumps(lock))
        self.commit()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"invalid committed source lock", result.stderr)
        self.assertFalse(result.stdout)

    def test_wrong_allowlist_target_fails_closed(self):
        self.seed()
        path = self.repo / "metadata/adaptation-allowlist.json"
        allow = json.loads(path.read_text())
        allow["target"] = {"commit": "a" * 40, "repository": "not-the-locked-repository"}
        path.write_text(json.dumps(allow))
        self.commit()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"allowlist target disagrees", result.stderr)
        self.assertFalse(result.stdout)

    def test_orphaned_adaptation_remains_reviewable(self):
        self.seed()
        path = self.repo / "metadata/adaptation-allowlist.json"
        allow = json.loads(path.read_text())
        for name in ("src/intern/unchanged.h", "src/intern/missing_adaptation.cpp"):
            allow["entries"].append({"path": name, "targetBlob": "a" * 40,
                                     "adaptedSha256": "b" * 64, "reason": "obsolete"})
        path.write_text(json.dumps(allow))
        self.commit()
        value = json.loads(self.invoke().stdout)
        rows = {row["path"]: row for row in value["entries"]}
        self.assertTrue(rows["src/intern/unchanged.h"]["orphanAdaptation"])
        self.assertEqual(rows["src/intern/missing_adaptation.cpp"]["status"], "orphan_adaptation_only")
        self.assertEqual(value["counts"]["orphanAdaptationPaths"], 2)

    def add_reviewed_extra(self):
        proof = self.seed()
        path = "src/intern/dxf_table_helper.h"
        data = (self.repo / path).read_bytes()
        manifest = (self.repo / "metadata/libdxfrw-target-source-manifest.txt").read_bytes()
        family = "bounded transport"
        evidence_path = "docs/research/review.json"
        entry = {"path": path, "mode": "100644", "blob": self.oid(data),
                 "sha256": hashlib.sha256(data).hexdigest(), "family": family,
                 "evidence": evidence_path}
        evidence = {"schema": 1, "kind": "parity-source-family-review",
                    "candidateCommit": proof, "targetCommit": "f" * 40,
                    "targetManifestSha256": hashlib.sha256(manifest).hexdigest(), "family": family,
                    "standaloneExtras": [{"path": path, "candidateMode": "100644",
                        "candidateBlob": entry["blob"], "candidateSha256": entry["sha256"],
                        "lockedTargetBlob": None, "classification": "bounded helper"}]}
        allowlist_path = self.repo / "metadata/adaptation-allowlist.json"
        allowlist = json.loads(allowlist_path.read_text())
        allowlist["standaloneOnly"] = [entry]
        allowlist_path.write_text(json.dumps(allowlist))
        self.put(evidence_path, json.dumps(evidence).encode())
        return path, evidence_path, self.commit()

    def test_reviewed_extra_is_bound_to_committed_source_and_ancestor(self):
        path, evidence, commit = self.add_reviewed_extra()
        result = self.invoke()
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        rows = {row["path"]: row for row in json.loads(result.stdout)["entries"]}
        self.assertEqual(rows[path]["status"], "extra_reviewed")
        self.put(path, b"dirty source not considered\n")
        self.put(evidence, b"dirty evidence not considered\n")
        self.assertEqual(result.stdout, self.invoke().stdout)
        run(self.repo, "checkout", "--", evidence)
        self.commit()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"source mode or digest changed", result.stderr)

    def test_reviewed_extra_rejects_committed_mode_change(self):
        path, _, _ = self.add_reviewed_extra()
        run(self.repo, "update-index", "--chmod=+x", path)
        run(self.repo, "-c", "user.name=Test", "-c", "user.email=test@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "mode changed")
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"source mode or digest changed", result.stderr)

    def test_committed_source_symlink_without_suffix_is_rejected(self):
        self.seed()
        link = self.repo / "src/intern/link"
        try:
            link.symlink_to("../intern", target_is_directory=True)
        except OSError as exc:
            self.skipTest("symlink unavailable: " + str(exc))
        self.commit()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"unsupported source file type", result.stderr)

    def test_committed_unknown_source_extension_is_rejected(self):
        self.seed()
        self.put("src/intern/unclassified.c", b"int unreviewed;\n")
        self.commit()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"unsupported source-tree file", result.stderr)

    def test_committed_gitlink_without_suffix_is_rejected(self):
        proof = self.seed()
        run(self.repo, "update-index", "--add", "--cacheinfo", "160000," + proof + ",src/vendor")
        run(self.repo, "-c", "user.name=Test", "-c", "user.email=test@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "gitlink")
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"unsupported source file type", result.stderr)

    def test_mode_change_is_not_silently_ignored(self):
        self.seed()
        path = self.repo / "src/intern/unchanged.h"
        path.chmod(0o755)
        self.commit()
        value = json.loads(self.invoke().stdout)
        row = next(row for row in value["entries"] if row["path"] == "src/intern/unchanged.h")
        self.assertTrue(row["modeChanged"])
        self.assertEqual(value["counts"]["modeChanges"], 1)


if __name__ == "__main__":
    unittest.main()
