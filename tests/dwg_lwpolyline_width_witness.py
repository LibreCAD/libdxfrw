#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the authored variable-width DWG fixtures and optional LibreDWG readback."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from dwg_basic_geometry_witness import compare, compare_polylines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--version", required=True, choices=("AC1015", "AC1018"))
    parser.add_argument("--dwgread")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    path = root / "tests/fixtures/dwg" / ("lwpolyline_width_" + args.version + ".dwg")
    registry = json.loads((root / "metadata/fixture-registry.json").read_text())
    row, = (r for r in registry["fixtures"] if r["path"] == path.relative_to(root).as_posix())
    data = path.read_bytes()
    if (data[:6] != args.version.encode() or len(data) != row["size"]
            or hashlib.sha256(data).hexdigest() != row["sha256"]):
        raise ValueError(f"{path}: fixture identity differs")

    # Values are authored in fixtures/generators/lwpolyline_width.cs.
    expected = (1, 7, 0.5, 0, 0, 0, 1, 3, 3,
                1, 2, 0.25, 0.5, 0.5, 0,
                4, 6, 0.75, 1, -0.25, 0,
                8, 3, 1.25, 1.5, 0, 0)
    output = subprocess.check_output([args.reader, str(path)], text=True, timeout=90)
    actual = [tuple(map(float, line.split()[1:]))
              for line in output.splitlines() if line.startswith("W ")]
    compare({"W": actual}, {"W": [expected]}, path, {"W": 1})
    if args.dwgread:
        compare_polylines(args.reader, args.dwgread, path, 1)
    print(f"{args.version}: variable widths and bulges match authored values"
          + (" and LibreDWG" if args.dwgread else ""))


if __name__ == "__main__":
    main()
