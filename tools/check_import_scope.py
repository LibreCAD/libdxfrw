#!/usr/bin/env python3
"""Verify the imported source tree against the locked target manifest."""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

if __package__:
    from .parity_extra_sources import (git_blob as extra_git_blob, git_source_verifier,
        is_reviewable_source, read_worktree_evidence, reject_index_links, validate_extra_sources)
else:
    from parity_extra_sources import (git_blob as extra_git_blob, git_source_verifier,
        is_reviewable_source, read_worktree_evidence, reject_index_links, validate_extra_sources)


def git_blob(data: bytes) -> str:
    return hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def check(root: Path, manifest_path: Path, allowlist_path: Path) -> None:
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("schema") != "libdxfrw-target-source-manifest-v1":
        raise ValueError("unsupported source manifest schema")
    target_prefix = "libraries/libdxfrw/"
    entries = {item["path"]: item for item in manifest["entries"]}
    allowlist = json.loads(allowlist_path.read_text(encoding="utf-8"))
    allowed = set(allowlist.get("allowedPaths", []))
    adaptations = {item.get("path"): item for item in allowlist.get("entries", [])
                   if isinstance(item, dict) and item.get("path")}
    sources = {}
    source_root = root / "src"
    reject_index_links(root)
    if source_root.is_symlink():
        raise ValueError("source root is a symlink")
    for path in source_root.rglob("*"):
        if path.is_symlink():
            raise ValueError("source tree contains a symlink: " + path.relative_to(root).as_posix())
        if not path.is_file():
            continue
        relative = path.relative_to(root).as_posix()
        if not is_reviewable_source(relative):
            continue
        if path.is_file():
            data = path.read_bytes()
            sources[relative] = {"mode": "100755" if path.stat().st_mode & 0o111 else "100644",
                                 "blob": extra_git_blob(data), "sha256": sha256(data)}
    lock = json.loads((root / "metadata/libdxfrw-target-lock.json").read_text(encoding="utf-8"))
    manifest_lock = lock.get("manifest", {})
    if manifest_lock.get("path") != "metadata/libdxfrw-target-source-manifest.txt":
        raise ValueError("unexpected locked source manifest path")
    locked_text = read_worktree_evidence(root, manifest_lock["path"])
    if sha256(locked_text) != manifest_lock.get("sha256"):
        raise ValueError("locked source manifest digest mismatch")
    locked_rows = {}
    for line in locked_text.decode("utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        columns = line.split("|")
        if len(columns) != 4 or columns[0] in locked_rows:
            raise ValueError("invalid or duplicate locked source manifest row")
        locked_rows[columns[0]] = (columns[1], columns[2])
    if len(locked_rows) != manifest_lock.get("entries"):
        raise ValueError("locked source manifest count mismatch")
    if len(entries) != len(manifest["entries"]) or {
            path: (row.get("mode"), row.get("blob")) for path, row in entries.items()
    } != locked_rows or manifest.get("targetCommit") != lock.get("libreCAD", {}).get("commit"):
        raise ValueError("JSON source manifest disagrees with locked source manifest")
    reviewed = validate_extra_sources(
        allowlist, {path[len(target_prefix):] for path in entries if path.startswith(target_prefix)},
        sources, lambda path: read_worktree_evidence(root, path),
        lock.get("libreCAD", {}).get("commit", ""), lock.get("manifest", {}).get("sha256", ""),
        git_source_verifier(root, "HEAD"))
    for target_path, entry in entries.items():
        if not target_path.startswith(target_prefix):
            raise ValueError(f"manifest path outside target root: {target_path}")
        local = root / target_path[len(target_prefix):]
        if not local.is_file():
            raise ValueError(f"imported file missing: {local}")
        data = local.read_bytes()
        if git_blob(data) == entry["blob"]:
            continue
        local_name = target_path[len(target_prefix):]
        adaptation = adaptations.get(target_path) or adaptations.get(local_name)
        if adaptation is None:
            raise ValueError(f"unallowlisted imported blob change: {target_path}")
        if adaptation.get("targetBlob") != entry["blob"]:
            raise ValueError(f"allowlist target blob mismatch: {target_path}")
        if adaptation.get("adaptedSha256") != sha256(data):
            raise ValueError(f"allowlist adapted hash mismatch: {target_path}")
    for path in root.rglob("*"):
        if not path.is_file():
            continue
        relative = path.relative_to(root).as_posix()
        if not relative.startswith("src/") or not is_reviewable_source(relative):
            continue
        # Some standalone-only compatibility helpers are intentionally kept
        # outside the target snapshot.  Their paths are explicitly recorded
        # in the allowlist so this check remains closed-world without forcing
        # those helpers into the LibreCAD source manifest.
        if relative in allowed or relative in reviewed:
            continue
        if target_prefix + relative not in entries:
            raise ValueError(f"unlocked source-root file: {relative}")


def self_test() -> None:
    assert git_blob(b"int x;\n") == "6d1a0d47b7f73eacb962f3711df06b21ed11f7ca"
    print("check_import_scope self-test: PASS")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--manifest", type=Path,
                        default=Path("metadata/libdxfrw-target-source-manifest.json"))
    parser.add_argument("--allowlist", type=Path,
                        default=Path("metadata/adaptation-allowlist.json"))
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)
    if args.self_test:
        self_test()
        return 0
    try:
        check(args.root.resolve(), args.manifest.resolve(), args.allowlist.resolve())
        print("Import scope check: PASS")
        return 0
    except (OSError, ValueError, KeyError, json.JSONDecodeError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
