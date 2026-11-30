#!/usr/bin/env python3
"""Apply the replayed FreeCAD candidate to a clean disposable Git checkout.

This modifies the selected checkout. It checks the pinned archive and tracked
base, installs only the replayed candidate files, and restores their
original bytes on an ordinary failure. Use a disposable checkout: abrupt
termination, concurrent edits, ignored files and submodules are not covered.
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

import replay_freecad_import_patches as replay


def git(root, *args, check=True):
    return subprocess.run(["git", "-c", "core.autocrlf=input", "-C", str(root), *args], capture_output=True,
                          text=True, check=check)


def checkout_matches_archive(contents, archived):
    """Accept exact bytes or a uniform CRLF checkout of an LF-only blob."""
    if contents == archived:
        return True
    if b"\r" in archived or b"\r\n" not in contents:
        return False
    without_crlf = contents.replace(b"\r\n", b"")
    return b"\n" not in without_crlf and b"\r" not in without_crlf and contents.replace(b"\r\n", b"\n") == archived


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", required=True, type=Path)
    parser.add_argument("--source-archive", required=True, type=Path)
    parser.add_argument("--patch-dir", type=Path,
                        default=Path(__file__).resolve().parents[2] / "docs" / "patches")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="freecad-candidate-output-") as temp:
        apply_candidate(args, Path(temp))


def apply_candidate(args, output):
    root = args.source_root.resolve(strict=True)
    archive = args.source_archive.resolve(strict=True)
    patch_dir = args.patch_dir.resolve(strict=True)
    replay_args = [sys.executable, str(Path(replay.__file__).resolve()),
                   "--source-archive", str(archive), "--patch-dir", str(patch_dir)]
    prepared = subprocess.run(replay_args + ["--output-dir", str(output)],
                              capture_output=True, text=True, check=False)
    if prepared.returncode:
        raise RuntimeError("candidate source replay failed:\n" + prepared.stderr.strip())
    expected = json.loads(prepared.stdout)
    files = replay.files_for_archive(expected["archiveSha256"], expected["sourceCommit"])
    if set(expected["outputSha256"]) != set(files):
        raise ValueError("candidate replay returned an unexpected source-file inventory")
    if Path(git(root, "rev-parse", "--show-toplevel").stdout.strip()).resolve() != root:
        raise ValueError("source root must be the Git worktree root")
    if git(root, "rev-parse", "HEAD").stdout.strip() != expected["sourceCommit"]:
        raise ValueError("source checkout HEAD differs from the archive commit")
    if (git(root, "diff", "--name-only", "--ignore-submodules=all").stdout
            or git(root, "diff", "--cached", "--name-only", "--ignore-submodules=all").stdout
            or git(root, "ls-files", "--others", "--exclude-standard").stdout):
        raise ValueError("source checkout contains tracked or untracked changes")
    originals = {}
    for relative in files:
        item = root / relative
        if not item.is_file() or item.is_symlink():
            raise ValueError("candidate source must be a regular file: " + relative)
        originals[relative] = item.read_bytes()
    with tarfile.open(archive, "r:gz") as source_archive:
        for relative, contents in originals.items():
            member = source_archive.getmember("FreeCAD-" + expected["sourceCommit"] + "/" + relative)
            source_file = source_archive.extractfile(member)
            archived = source_file.read() if source_file is not None else None
            blob = subprocess.run(["git", "-C", str(root), "cat-file", "blob", "HEAD:" + relative],
                                  capture_output=True, check=True).stdout
            if archived is None or blob != archived or not checkout_matches_archive(contents, archived):
                raise ValueError("checkout source differs from archive: " + relative)
    try:
        for relative in files:
            (root / relative).write_bytes((output / relative).read_bytes())
        compared = subprocess.run(replay_args + ["--candidate-root", str(root)],
                                  capture_output=True, text=True, check=False)
        if compared.returncode:
            raise RuntimeError("candidate comparison failed:\n" + compared.stderr.strip())
        result = json.loads(compared.stdout)
        changed = set(git(root, "diff", "--name-only", "HEAD", "--ignore-submodules=all").stdout.splitlines())
        if changed != set(files):
            raise ValueError("applied candidate changed an unexpected tracked-file set")
    except Exception as exc:
        failures = []
        for relative, contents in originals.items():
            try:
                target = root / relative
                target.write_bytes(contents)
                if target.read_bytes() != contents:
                    failures.append(relative + ": restored bytes differ")
            except OSError as restore_error:
                failures.append(relative + ": " + str(restore_error))
        if failures:
            raise RuntimeError("candidate application failed; rollback incomplete: " + "; ".join(failures)) from exc
        raise RuntimeError("candidate application failed; original file bytes restored") from exc
    print(json.dumps({"ok": True, "sourceCommit": result["sourceCommit"],
                      "archiveSha256": result["archiveSha256"], "candidateProfile": result["candidateProfile"],
                      "patchCount": result["patchCount"],
                      "outputSha256": result["outputSha256"]}, sort_keys=True))


if __name__ == "__main__":
    main()
