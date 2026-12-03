#!/usr/bin/env python3
"""Replay the ordered FreeCAD importer candidate against its source archive.

This is a source-application check, not a build or interoperability claim. It
reads the selected files from a hash-bound FreeCAD source archive into a disposable
directory, applies the patches there and optionally compares the result with a
local candidate checkout, or exports to an explicitly supplied empty directory.
It never changes the archive or candidate checkout.
Update PATCHES or the source-specific EXTRA_PATCHES in application order
whenever the downstream chain changes. The historical five-file archive is
replayed with its original 20-patch profile, not the later Draft patch chain.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tarfile
import tempfile

ARCHIVES = {
    "29bdfe30632e084c0b6d015a1258f0ff75b8ed84fca660cec4e74fd4e2604bb9":
        "d956ec561639cfa83f755504b1b3358ea799428e",
    "5ba6c1409d59405dfdb0ddac9922633171b6d9117e9776913b3ca0888b3870f4":
        "157bfcb7462a733b03a7d041aeaa79fee7aff7a3",
    # git archive of FILES only, with the FreeCAD-<commit>/ prefix and gzip -n.
    "008c9834581375624d26a2b264995b65cb8b10bd7a3234e3771cce6bd3fc3225":
        "477a7041803823a1fcae528133cb07ee5533b1b2",
    "efd717b80f82d6c4ba10debc3c4fca5408cf57cb63fc9cccd8c594fb4fb040e7":
        "477a7041803823a1fcae528133cb07ee5533b1b2",
}
# Earlier candidate receipts describe the normalized outputs. For this newer
# source retain upstream's CRLF header instead of rewriting the entire file.
PRESERVE_NEWLINES = {"477a7041803823a1fcae528133cb07ee5533b1b2"}
# This archive predates the Draft source and the 46 later patches. A source
# commit alone does not identify the candidate profile: the full archive at
# the same commit supplies six files and receives the current chain.
HISTORICAL_PATCH_COUNT = 20
HISTORICAL_FIVE_FILE_ARCHIVES = {
    "008c9834581375624d26a2b264995b65cb8b10bd7a3234e3771cce6bd3fc3225",
}
FILES = (
    "src/Mod/Import/App/dxf/ImpExpDxf.cpp",
    "src/Mod/Import/App/dxf/ImpExpDxf.h",
    "src/Mod/Import/App/dxf/dxf.cpp",
    "src/Mod/Import/App/dxf/dxf.h",
    "src/Mod/Import/importtests/TestImportDXF.py",
)
EXTRA_FILES = {
    "477a7041803823a1fcae528133cb07ee5533b1b2": ("src/Mod/Draft/importDXF.py",),
}


def files_for_commit(commit):
    return FILES + EXTRA_FILES.get(commit, ())


def files_for_archive(archive_hash, commit):
    if archive_hash in HISTORICAL_FIVE_FILE_ARCHIVES:
        return FILES
    return files_for_commit(commit)

PATCHES = (
    "freecad-p8-default-solid-ocs-2026-11-15.patch",
    "freecad-p8-default-planar-3dface-2026-11-15.patch",
    "freecad-p8-default-classic-polyline-flags-2026-11-15.patch",
    "freecad-p8-default-bounded-polyface-2026-11-15.patch",
    "freecad-p8-default-open-polygon-mesh-2026-11-15.patch",
    "freecad-p8-default-closed-polygon-mesh-2026-11-15.patch",
    "freecad-p8-default-shared-mesh-layer-2026-11-16.patch",
    "freecad-p8-default-block-mesh-layer-refusal-2026-11-16.patch",
    "freecad-p8-default-mesh-parent-aci-color-2026-11-16.patch",
    "freecad-p8-default-mesh-color-consistency-2026-11-16.patch",
    "freecad-p8-default-polyface-uniform-face-aci-2026-11-16.patch",
    "freecad-p8-default-mixed-face-no-color-2026-11-16.patch",
    "freecad-p8-default-mixed-vertex-no-color-2026-11-16.patch",
    "freecad-p8-default-byblock-no-color-2026-11-16.patch",
    "freecad-p8-default-off-layer-color-2026-11-16.patch",
    "freecad-p8-off-layer-no-group-diagnostic-2026-11-16.patch",
    "freecad-p8-frozen-layer-initial-visibility-2026-11-16.patch",
    "freecad-p8-layer-color-range-guard-2026-11-16.patch",
    "freecad-p8-layer-color-syntax-guard-2026-11-16.patch",
    "freecad-p8-layer-color-sign-whitespace-2026-11-16.patch",
)
# This profile was authored and validated against the newer pinned source;
# keep older source baselines on their previously recorded patch chain.
EXTRA_PATCHES = {
    "477a7041803823a1fcae528133cb07ee5533b1b2": (
        "freecad-p8-mesh-bylayer-display-2026-11-27.patch",
        "freecad-p8-3dface-block-layer-report-2026-11-27.patch",
        "freecad-p8-block-geometry-layer-report-2026-11-27.patch",
        "freecad-p8-block-original-layer-metadata-2026-11-28.patch",
        "freecad-p8-original-layer-persistence-2026-11-28.patch",
        "freecad-p8-block-recursion-guard-2026-11-28.patch",
        "freecad-p8-block-recursion-shared-boundary-2026-11-28.patch",
        "freecad-p8-nested-insert-layer-report-2026-11-28.patch",
        "freecad-p8-block-annotation-depth-2026-11-28.patch",
        "freecad-p8-block-annotation-budget-2026-11-28.patch",
        "freecad-p8-block-transform-sharing-2026-11-28.patch",
        "freecad-p8-block-base-points-2026-11-28.patch",
        "freecad-p8-insert-ocs-2026-11-28.patch",
        "freecad-p8-insert-normal-units-2026-11-28.patch",
        "freecad-p8-block-text-ocs-2026-11-28.patch",
        "freecad-p8-insert-normal-validation-2026-11-28.patch",
        "freecad-p8-strict-number-helper-2026-11-28.patch",
        "freecad-p8-block-text-scale-loss-2026-11-28.patch",
        "freecad-p8-block-text-shear-control-2026-11-28.patch",
        "freecad-p8-bounded-minsert-2026-11-28.patch",
        "freecad-p8-array-annotation-budget-2026-11-28.patch",
        "freecad-p8-minsert-inch-negative-control-2026-11-28.patch",
        "freecad-p8-minsert-ocs-overflow-2026-11-28.patch",
        "freecad-p8-circle-arc-ocs-2026-11-28.patch",
        "freecad-p8-lwpolyline-ocs-2026-11-28.patch",
        "freecad-p8-lwpolyline-closed-ocs-control-2026-11-28.patch",
        "freecad-p8-classic-polyline-ocs-2026-11-28.patch",
        "freecad-p8-nested-3dface-units-2026-11-28.patch",
        "freecad-p8-insert-transform-validation-2026-11-28.patch",
        "freecad-p8-direct-insert-overflow-preflight-2026-11-28.patch",
        "freecad-p8-nested-leaf-overflow-2026-11-28.patch",
        "freecad-p8-empty-nested-insert-buckets-2026-11-28.patch",
        "freecad-p8-composed-leaf-insert-overflow-2026-11-28.patch",
        "freecad-p8-nested-composed-overflow-2026-11-28.patch",
        "freecad-p8-bounded-block-graph-overflow-2026-11-28.patch",
        "freecad-p8-graph-3dface-units-2026-11-28.patch",
        "freecad-p8-text-nonfinite-transform-2026-11-28.patch",
        "freecad-p8-text-numeric-validation-2026-11-28.patch",
        "freecad-p8-dimension-numeric-validation-2026-11-28.patch",
        "freecad-p8-block-dimension-refusal-2026-11-28.patch",
        "freecad-p8-translation-dimension-instances-2026-11-28.patch",
        "freecad-p8-dimension-source-diagnostics-2026-11-28.patch",
        "freecad-p8-text-source-diagnostics-2026-11-28.patch",
        "freecad-p8-dimension-angle-degrees-2026-11-28.patch",
        "freecad-p8-dimension-planar-rotation-2026-11-28.patch",
        "freecad-p8-draft-dimension-angle-radians-2026-11-29.patch",
        "freecad-p8-solid-strict-corners-2026-11-30.patch",
    ),
}


def patches_for_archive(archive_hash, commit):
    if archive_hash in HISTORICAL_FIVE_FILE_ARCHIVES:
        return PATCHES[:HISTORICAL_PATCH_COUNT]
    return PATCHES + EXTRA_PATCHES.get(commit, ())


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-archive", required=True, type=Path)
    parser.add_argument("--candidate-root", type=Path)
    parser.add_argument("--output-dir", type=Path,
                        help="copy the verified files to an existing empty directory")
    parser.add_argument("--patch-dir", type=Path,
                        default=Path(__file__).resolve().parents[2] / "docs" / "patches")
    args = parser.parse_args()
    archive_hash = digest(args.source_archive)
    source_commit = ARCHIVES.get(archive_hash)
    if source_commit is None:
        raise ValueError("FreeCAD source archive SHA-256 does not match a recorded baseline")
    files = files_for_archive(archive_hash, source_commit)
    patch_dir = args.patch_dir.resolve()
    patch_hashes = {}
    with tempfile.TemporaryDirectory(prefix="freecad-patch-replay-") as temp:
        root = Path(temp)
        crlf_files = []
        with tarfile.open(args.source_archive, "r:gz") as archive:
            for relative in files:
                try:
                    member = archive.getmember("FreeCAD-" + source_commit + "/" + relative)
                except KeyError as exc:
                    raise ValueError("source archive lacks required candidate file: " + relative) from exc
                if not member.isfile() or member.size > 20 * 1024 * 1024:
                    raise ValueError("unexpected archive entry: " + relative)
                source = archive.extractfile(member)
                if source is None:
                    raise ValueError("unreadable archive entry: " + relative)
                target = root / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                data = source.read()
                if source_commit in PRESERVE_NEWLINES and b"\r\n" in data:
                    if b"\n" in data.replace(b"\r\n", b""):
                        raise ValueError("mixed source line endings: " + relative)
                    crlf_files.append(relative)
                target.write_bytes(data)
        patches = patches_for_archive(archive_hash, source_commit)
        for name in patches:
            patch = patch_dir / name
            patch_hashes[name] = digest(patch)
            # The upstream header contains CRLF bytes, while this patch chain
            # was produced with input normalization. Do not depend on the
            # caller's global core.autocrlf setting.
            proc = subprocess.run(["git", "-c", "core.autocrlf=input", "apply", "--unidiff-zero", str(patch)], cwd=root,
                                  capture_output=True, text=True, check=False)
            if proc.returncode:
                raise RuntimeError("patch failed: " + name + "\n" + proc.stderr.strip())
        for relative in crlf_files:
            target = root / relative
            data = target.read_bytes().replace(b"\r\n", b"\n")
            target.write_bytes(data.replace(b"\n", b"\r\n"))
        actual_files = set()
        for item in root.rglob("*"):
            if item.is_symlink():
                raise ValueError("patch created an unexpected symlink: " + str(item.relative_to(root)))
            if item.is_file():
                actual_files.add(item.relative_to(root).as_posix())
            elif not item.is_dir():
                raise ValueError("patch created an unexpected entry: " + str(item.relative_to(root)))
        if actual_files != set(files):
            raise ValueError("patch replay changed the expected source-file inventory")
        output_hashes = {relative: digest(root / relative) for relative in files}
        if args.candidate_root:
            for relative, expected in output_hashes.items():
                if digest(args.candidate_root / relative) != expected:
                    raise ValueError("candidate file differs from replay: " + relative)
        if args.output_dir:
            destination = args.output_dir.resolve(strict=True)
            if not destination.is_dir() or any(destination.iterdir()):
                raise ValueError("output directory must exist and be empty")
            for relative in files:
                target = destination / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as stream:
                    stream.write((root / relative).read_bytes())
        profile = ("historical-five-file-20-patch" if archive_hash in HISTORICAL_FIVE_FILE_ARCHIVES
                   else "source-specific-current-chain")
        print(json.dumps({"sourceCommit": source_commit, "archiveSha256": archive_hash,
                          "candidateProfile": profile,
                          "patchCount": len(patches), "patchSha256": patch_hashes,
                          "outputSha256": output_hashes,
                          "candidateCompared": args.candidate_root is not None}, sort_keys=True))


if __name__ == "__main__":
    main()
