#!/usr/bin/env python3
"""Validate hash-bound standalone-only source dispositions.

A disposition classifies one source blob against one locked target. It does
not claim a route works, that two implementations are equivalent, or that a
format is supported. Callers supply either committed-tree or worktree bytes.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
from typing import Callable, Mapping

_SHA1 = re.compile(r"[0-9a-f]{40}\Z")
_SHA256 = re.compile(r"[0-9a-f]{64}\Z")
_FIELDS = {"path", "mode", "blob", "sha256", "family", "evidence"}


_SOURCE_BUILD_FILES = {"src/Makefile.am", "src/source-files.am", "src/Makefile.in"}


def is_reviewable_source(path: str) -> bool:
    """Classify only recognized source files and known generated build files."""
    if path.endswith((".h", ".cpp")):
        return True
    if path in _SOURCE_BUILD_FILES:
        return False
    raise ValueError("unsupported source-tree file: " + path)


def git_blob(data: bytes) -> str:
    return hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\0" + data).hexdigest()


def read_worktree_evidence(root: Path, path: str) -> bytes:
    current = root
    for part in path.split("/"):
        current = current / part
        if current.is_symlink():
            raise ValueError("standalone-only evidence must not be a symlink: " + path)
    if not current.is_file():
        raise ValueError("standalone-only evidence is missing: " + path)
    return current.read_bytes()


def _is_git_toplevel(root: Path) -> bool:
    try:
        result = subprocess.run(["git", "-C", str(root), "rev-parse", "--show-toplevel"],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except FileNotFoundError:
        return False
    if result.returncode != 0:
        return False
    return Path(result.stdout.decode("utf-8").strip()).resolve() == root.resolve()


def reject_index_links(root: Path) -> None:
    """Reject indexed source symlinks and gitlinks, including empty gitlinks."""
    if not _is_git_toplevel(root):
        if (root / ".git").exists():
            raise ValueError("cannot identify source Git checkout")
        return  # A source archive has no index; worktree checks still apply.
    result = subprocess.run(["git", "-C", str(root), "ls-files", "--stage", "-z", "--", "src"],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode != 0:
        raise ValueError("cannot inspect source Git index")
    for row in result.stdout.split(b"\0"):
        if not row:
            continue
        metadata, separator, path = row.partition(b"\t")
        fields = metadata.split()
        if not separator or len(fields) != 3:
            raise ValueError("invalid source index entry")
        if fields[0] in (b"120000", b"160000"):
            raise ValueError("source index contains a symlink or gitlink: " + path.decode("utf-8", "replace"))


def git_source_verifier(root: Path, candidate: str) -> Callable[[str, str, str, str], bool]:
    """Prove a reviewed file came from an ancestor commit of the candidate."""
    checked_commits: dict[str, bool] = {}
    checked_checkout = False
    def verify(commit: str, path: str, mode: str, blob: str) -> bool:
        nonlocal checked_checkout
        if not checked_checkout:
            if not _is_git_toplevel(root):
                raise ValueError("Git checkout and ancestor history required for standalone-only provenance")
            checked_checkout = True
        if commit not in checked_commits:
            result = subprocess.run(["git", "-C", str(root), "merge-base", "--is-ancestor",
                                     commit, candidate], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            checked_commits[commit] = result.returncode == 0
        if not checked_commits[commit]:
            return False
        result = subprocess.run(["git", "-C", str(root), "ls-tree", "-z", commit, "--", path],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if result.returncode != 0:
            return False
        rows = [row for row in result.stdout.split(b"\0") if row]
        if len(rows) != 1 or b"\t" not in rows[0]:
            return False
        metadata, found = rows[0].split(b"\t", 1)
        return (metadata == (mode + " blob " + blob).encode("ascii")
                and found == path.encode("utf-8"))
    return verify


def _canonical_path(value: object, prefix: str, suffixes: tuple[str, ...]) -> bool:
    if not isinstance(value, str) or not value.startswith(prefix) or "\\" in value:
        return False
    parts = value.split("/")
    return (all(part not in ("", ".", "..") for part in parts)
            and str(PurePosixPath(value)) == value and value.endswith(suffixes))


def validate_extra_sources(allowlist: dict, target_paths: set[str],
                           sources: Mapping[str, Mapping[str, str]],
                           read_evidence: Callable[[str], bytes],
                           target_commit: str,
                           target_manifest_sha256: str,
                           verify_source: Callable[[str, str, str, str], bool]) -> set[str]:
    """Return validated source paths or raise ValueError on stale provenance."""
    paths = allowlist.get("allowedPaths")
    if not isinstance(paths, list) or any(not isinstance(path, str) for path in paths):
        raise ValueError("invalid adaptation allowedPaths")
    if any(path == "src" or path.startswith("src/") for path in paths):
        raise ValueError("source paths in allowedPaths are not permitted; use standaloneOnly")
    records = allowlist.get("standaloneOnly", [])
    if not isinstance(records, list):
        raise ValueError("standaloneOnly must be a list")
    validated: set[str] = set()
    evidence_cache: dict[str, dict] = {}
    for record in records:
        if not isinstance(record, dict) or set(record) != _FIELDS:
            raise ValueError("standalone-only entry has missing or unrecognized fields")
        path = record["path"]
        if not _canonical_path(path, "src/", (".h", ".cpp")):
            raise ValueError("invalid standalone-only source path")
        if path in validated:
            raise ValueError("duplicate standalone-only source path: " + path)
        if path in target_paths:
            raise ValueError("standalone-only path is present in target: " + path)
        source = sources.get(path)
        if source is None:
            raise ValueError("standalone-only source is missing: " + path)
        mode, blob, digest = record["mode"], record["blob"], record["sha256"]
        if mode not in ("100644", "100755") or not isinstance(blob, str) or not _SHA1.fullmatch(blob) or not isinstance(digest, str) or not _SHA256.fullmatch(digest):
            raise ValueError("invalid standalone-only mode or digest: " + path)
        if source.get("mode") != mode or source.get("blob") != blob or source.get("sha256") != digest:
            raise ValueError("standalone-only source mode or digest changed: " + path)
        family, evidence_path = record["family"], record["evidence"]
        if not isinstance(family, str) or not family.strip() or not _canonical_path(evidence_path, "docs/research/", (".json",)):
            raise ValueError("invalid standalone-only family or evidence: " + path)
        if evidence_path not in evidence_cache:
            try:
                evidence = json.loads(read_evidence(evidence_path))
            except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
                raise ValueError("cannot read standalone-only evidence: " + evidence_path) from exc
            if not isinstance(evidence, dict):
                raise ValueError("invalid standalone-only evidence: " + evidence_path)
            evidence_cache[evidence_path] = evidence
        evidence = evidence_cache[evidence_path]
        if (evidence.get("schema") != 1 or evidence.get("kind") != "parity-source-family-review"
                or evidence.get("targetCommit") != target_commit
                or evidence.get("targetManifestSha256") != target_manifest_sha256
                or evidence.get("family") != family
                or not isinstance(evidence.get("candidateCommit"), str)
                or not _SHA1.fullmatch(evidence["candidateCommit"])):
            raise ValueError("standalone-only evidence family or target mismatch: " + path)
        if not verify_source(evidence["candidateCommit"], path, mode, blob):
            raise ValueError("standalone-only evidence commit or source is not an ancestor: " + path)
        extras = evidence.get("standaloneExtras")
        if not isinstance(extras, list):
            raise ValueError("standalone-only evidence lacks reviewed extras: " + path)
        matches = [row for row in extras if isinstance(row, dict) and row.get("path") == path]
        if (len(matches) != 1 or matches[0].get("candidateMode") != mode
                or matches[0].get("candidateBlob") != blob
                or matches[0].get("candidateSha256") != digest
                or matches[0].get("lockedTargetBlob", "missing") is not None
                or not isinstance(matches[0].get("classification"), str)
                or not matches[0]["classification"].strip()):
            raise ValueError("standalone-only evidence source mismatch: " + path)
        validated.add(path)
    return validated
