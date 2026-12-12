#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Golden-master hashes of dwg2dxf output: the "no behaviour change" oracle.

    tools/golden_masters.py --dwg2dxf BUILD/dwg2dxf/dwg2dxf --update   # record
    tools/golden_masters.py --dwg2dxf BUILD/dwg2dxf/dwg2dxf --check    # compare
    tools/golden_masters.py --dwg2dxf ... --twice                      # determinism

Every input is converted to the default (input revision) and each target version
in ASCII and binary form, then
the ASCII output is converted once more to its own version (DXF round trip).
Each cell records the exit status and the SHA-256 of the produced file (or of
the diagnostic for a refusal), so a refusal is as stable a golden as an output.

Two sets: `committed` (tests/fixtures, hashes in tests/golden/committed.json)
and `local` (--samples DIR, default ~/doc/dwg; hashes stay outside the repo in
--local-file, default ~/.cache/libdxfrw-golden/local.json). A separate set of
generated DWG writer controls covers each output revision; arbitrary source
DWG import-to-DWG export is not a supported libdxfrw operation.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
VERSIONS = ("", "-R12", "-v2000", "-v2004", "-v2007", "-v2010", "-v2013", "-v2018")
SUFFIXES = {".dwg", ".dxf"}
TIMEOUT_S = 600
REWRITE_VERSIONS = ("2000", "2004", "2007", "2010", "2013", "2018")


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()[:24]


def convert(tool: str, src: Path, out: Path, version: str, binary: bool) -> dict:
    args = [tool, str(src), "-o", str(out)] + ([version] if version else []) + ["-y"] + (["-b"] if binary else [])
    try:
        r = subprocess.run(args, capture_output=True, timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return {"rc": "timeout"}
    if r.returncode == 0 and out.is_file():
        return {"rc": 0, "sha": sha(out.read_bytes())}
    # A refusal is golden too; hash the diagnostic with temp paths removed.
    text = (r.stdout + r.stderr).replace(str(src).encode(), b"<in>").replace(str(out).encode(), b"<out>")
    return {"rc": r.returncode, "diag": sha(text)}


def writer_control(writer: str, out: Path, version: str) -> dict:
    args = [writer, "--write-dwg-golden-control", str(out), version]
    try:
        r = subprocess.run(args, capture_output=True, timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return {"rc": "timeout"}
    if r.returncode == 0 and out.is_file():
        return {"rc": 0, "sha": sha(out.read_bytes())}
    text = (r.stdout + r.stderr).replace(str(out).encode(), b"<out>")
    return {"rc": r.returncode, "diag": sha(text)}


def cells(tool: str, writer: str, src: Path) -> dict:
    result = {}
    with tempfile.TemporaryDirectory(prefix="golden-") as tmp:
        for version in VERSIONS:
            for binary in (False, True):
                name = version or "default"
                key = f"{name}{'-b' if binary else ''}"
                out = Path(tmp) / f"{key}.dxf"
                result[key] = convert(tool, src, out, version, binary)
            first = Path(tmp) / f"{name}.dxf"
            if first.is_file():
                again = Path(tmp) / f"{name}-rt.dxf"
                result[f"{name}-rt"] = convert(tool, first, again, version, False)
    return result


def collect(tool: str, writer: str, files: list[Path], base: Path,
            jobs: int) -> dict:
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        rows = list(pool.map(lambda p: cells(tool, writer, p), files))
    return {str(p.relative_to(base)): row for p, row in zip(files, rows)}


def inputs(root: Path) -> list[Path]:
    return sorted(p for p in root.rglob("*") if p.suffix.lower() in SUFFIXES and p.is_file())


def diff(old: dict, new: dict) -> list[str]:
    out = []
    def visit(path: str, before: object, after: object) -> None:
        if isinstance(before, dict) and isinstance(after, dict):
            for key in sorted(set(before) | set(after)):
                visit(f"{path}/{key}" if path else str(key),
                      before.get(key), after.get(key))
        elif before != after:
            out.append(f"{path}: {before} -> {after}")
    visit("", old, new)
    return out


def writer_controls(writer: str) -> dict:
    result = {}
    with tempfile.TemporaryDirectory(prefix="golden-dwg-writer-") as tmp:
        for version in REWRITE_VERSIONS:
            out = Path(tmp) / f"rewrite-{version}.dwg"
            result[f"rewrite-{version}"] = writer_control(writer, out, version)
    return result


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dwg2dxf", required=True, help="built dwg2dxf executable")
    ap.add_argument("--writer", type=Path,
                    help="libdxfrw_dwg_local_roundtrip executable (defaults beside the build tree)")
    ap.add_argument("--fixtures", type=Path, default=ROOT / "tests" / "fixtures")
    ap.add_argument("--golden", type=Path, default=ROOT / "tests" / "golden" / "committed.json")
    ap.add_argument("--samples", type=Path, default=Path.home() / "doc" / "dwg",
                    help="local drawings (never committed); use --samples '' to skip")
    ap.add_argument("--local-file", type=Path,
                    default=Path.home() / ".cache" / "libdxfrw-golden" / "local.json")
    ap.add_argument("--jobs", type=int, default=8)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--update", action="store_true")
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--twice", action="store_true", help="run twice, report unstable cells")
    a = ap.parse_args()

    writer = a.writer
    if writer is None:
        executable = ("libdxfrw_dwg_local_roundtrip.exe" if sys.platform == "win32"
                      else "libdxfrw_dwg_local_roundtrip")
        writer = Path(a.dwg2dxf).resolve().parent.parent / executable
    if not writer.is_file():
        ap.error(f"DWG rewrite executable not found: {writer}; pass --writer")
    writer = str(writer)
    controls = writer_controls(writer)

    sets = [("committed", a.fixtures, a.golden)]
    if str(a.samples) not in ("", "."):
        sets.append(("local", a.samples, a.local_file))
    status = 0
    for label, root, store in sets:
        if not root.is_dir():
            print(f"{label}: no input directory {root}; skipped")
            continue
        files = inputs(root)
        now = collect(a.dwg2dxf, writer, files, root, a.jobs)
        now["__writer_controls__"] = controls
        if a.twice:
            repeated = collect(a.dwg2dxf, writer, files, root, a.jobs)
            repeated["__writer_controls__"] = writer_controls(writer)
            bad = diff(now, repeated)
            print(f"{label}: {len(files)} inputs, {len(bad)} unstable cells")
            print("\n".join("  " + b for b in bad[:30]))
            status |= bool(bad)
        elif a.update:
            store.parent.mkdir(parents=True, exist_ok=True)
            store.write_text(json.dumps(now, indent=1, sort_keys=True) + "\n")
            print(f"{label}: recorded {len(files)} inputs -> {store}")
        else:
            if not store.is_file():
                print(f"{label}: no golden file {store}; run --update first")
                status = 1
                continue
            bad = diff(json.loads(store.read_text()), now)
            print(f"{label}: {len(files)} inputs, {len(bad)} changed cells")
            print("\n".join("  " + b for b in bad[:50]))
            status |= bool(bad)
    return status


if __name__ == "__main__":
    sys.exit(main())
