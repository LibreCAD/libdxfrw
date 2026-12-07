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
--local-file, default ~/.cache/libdxfrw-golden/local.json).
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


def cells(tool: str, src: Path) -> dict:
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


def collect(tool: str, files: list[Path], base: Path, jobs: int) -> dict:
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        rows = list(pool.map(lambda p: cells(tool, p), files))
    return {str(p.relative_to(base)): row for p, row in zip(files, rows)}


def inputs(root: Path) -> list[Path]:
    return sorted(p for p in root.rglob("*") if p.suffix.lower() in SUFFIXES and p.is_file())


def diff(old: dict, new: dict) -> list[str]:
    out = []
    for name in sorted(set(old) | set(new)):
        for key in sorted(set(old.get(name, {})) | set(new.get(name, {}))):
            a, b = old.get(name, {}).get(key), new.get(name, {}).get(key)
            if a != b:
                out.append(f"{name} [{key}]: {a} -> {b}")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dwg2dxf", required=True, help="built dwg2dxf executable")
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

    sets = [("committed", a.fixtures, a.golden)]
    if str(a.samples) not in ("", "."):
        sets.append(("local", a.samples, a.local_file))
    status = 0
    for label, root, store in sets:
        if not root.is_dir():
            print(f"{label}: no input directory {root}; skipped")
            continue
        files = inputs(root)
        now = collect(a.dwg2dxf, files, root, a.jobs)
        if a.twice:
            bad = diff(now, collect(a.dwg2dxf, files, root, a.jobs))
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
