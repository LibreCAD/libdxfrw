#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Advisory differential: libdxfrw dwg2dxf vs libredwg dwg2dxf on local drawings.

    tools/diff_libredwg.py --dwg2dxf BUILD/dwg2dxf/dwg2dxf FILE.dwg [FILE.dwg ...]
                           [--libredwg DIR] [--json OUT]

libredwg is an independent oracle only: its tools are run as black boxes on the
user's own drawings, outputs live in a temporary directory that is deleted, and
nothing derived from them is committed or copied into the library (libredwg is
GPL-3.0-or-later, libdxfrw GPL-2.0-or-later). Both tools write ASCII DXF; the
report compares record counts per section/type and HEADER variables, so it
finds missing or extra records, not byte differences. Never gating.
"""
from __future__ import annotations

import argparse
import collections
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

SECTIONS = ("CLASSES", "TABLES", "BLOCKS", "ENTITIES", "OBJECTS")


def read_dxf(path: Path) -> tuple[dict, dict]:
    """Return ({section: Counter(type)}, {header var: value tuple})."""
    counts = {s: collections.Counter() for s in SECTIONS}
    header: dict[str, tuple] = {}
    with path.open("r", errors="replace") as handle:
        lines = handle.read().splitlines()
    section = var = None
    for i in range(0, len(lines) - 1, 2):
        code, value = lines[i].strip(), lines[i + 1].strip()
        if code == "0":
            if value == "SECTION":
                section = None
            elif value in ("ENDSEC", "EOF"):
                section = var = None
            elif section in counts:
                counts[section][value] += 1
        elif code == "2" and section is None and i >= 2 and lines[i - 2].strip() == "0" \
                and lines[i - 1].strip() == "SECTION":
            section = value
        elif section == "HEADER":
            if code == "9":
                var = value
                header[var] = ()
            elif var:
                header[var] += (f"{code}={value}",)
    return counts, header


def norm(items):
    """Canonical header value: numbers compare as rounded floats, text verbatim."""
    out = []
    for item in items or ():
        code, _, value = item.partition("=")
        try:
            out.append(f"{code}={float(value):.9g}")
        except ValueError:
            out.append(f"{code}={value.lower()}")
    return tuple(out)


def run(args: list[str], env: dict | None = None) -> bool:
    try:
        r = subprocess.run(args, capture_output=True, timeout=900, env=env)
    except subprocess.TimeoutExpired:
        return False
    return r.returncode == 0


def compare(ours: Path, theirs: Path) -> dict:
    a_counts, a_head = read_dxf(ours)
    b_counts, b_head = read_dxf(theirs)
    types = {}
    for section in SECTIONS:
        for t in sorted(set(a_counts[section]) | set(b_counts[section])):
            x, y = a_counts[section][t], b_counts[section][t]
            if x != y:
                types[f"{section}/{t}"] = {"libdxfrw": x, "libredwg": y}
    header = {v: {"libdxfrw": a_head.get(v), "libredwg": b_head.get(v)}
              for v in sorted(set(a_head) | set(b_head))
              if norm(a_head.get(v)) != norm(b_head.get(v))
              and v not in ("$HANDSEED", "$TDCREATE", "$TDUPDATE", "$TDUCREATE", "$TDUUPDATE",
                            "$TDINDWG", "$TDUSRTIMER", "$FINGERPRINTGUID", "$VERSIONGUID")}
    return {"type_count_mismatches": types, "header_mismatches": header}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dwg2dxf", required=True, help="built libdxfrw dwg2dxf")
    ap.add_argument("--libredwg", type=Path, default=Path.home() / "dev" / "libredwg",
                    help="built libredwg checkout (programs/.libs, src/.libs)")
    ap.add_argument("--json")
    ap.add_argument("files", nargs="+", type=Path)
    a = ap.parse_args()
    tool = a.libredwg / "programs" / ".libs" / "dwg2dxf"
    if not tool.is_file():
        print(f"libredwg dwg2dxf not found at {tool}", file=sys.stderr)
        return 2
    env = dict(os.environ, DYLD_LIBRARY_PATH=str(a.libredwg / "src" / ".libs"),
               LD_LIBRARY_PATH=str(a.libredwg / "src" / ".libs"))
    report = {}
    with tempfile.TemporaryDirectory(prefix="diff-libredwg-") as tmp:
        for src in a.files:
            ours, theirs = Path(tmp) / "ours.dxf", Path(tmp) / "theirs.dxf"
            for p in (ours, theirs):
                p.unlink(missing_ok=True)
            ok_a = run([a.dwg2dxf, str(src), "-o", str(ours), "-y"])
            ok_b = run([str(tool), "-y", "-o", str(theirs), str(src)], env)
            if ok_a and ok_b:
                report[src.name] = compare(ours, theirs)
            else:
                report[src.name] = {"skipped": {"libdxfrw_ok": ok_a, "libredwg_ok": ok_b}}
    for name, row in report.items():
        if "skipped" in row:
            print(f"{name}: skipped {row['skipped']}")
            continue
        mism = row["type_count_mismatches"]
        print(f"{name}: {len(mism)} type-count mismatches, {len(row['header_mismatches'])} header diffs")
        for t, c in list(mism.items())[:12]:
            print(f"    {t}: libdxfrw={c['libdxfrw']} libredwg={c['libredwg']}")
    if a.json:
        Path(a.json).write_text(json.dumps(report, indent=1, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
