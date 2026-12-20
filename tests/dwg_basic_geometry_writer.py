#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check generated basic geometry DWG files with independent field values."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from dwg_basic_geometry_witness import compare, libredwg_geometry, native_geometry

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
COUNTS = dict.fromkeys("LPCAERXSF", 2)
EXPECTED = {
    "E": [(1, 2, 3, 2, 0, 0, 0, 1, 0, 0.25, 0.375, 2.25), (-1, -2, 0, 4, 0, 0, 0, 0, 1, 0.5, 0, 6.283185307179586)],
    "R": [(4, 5, 6, 1, 2, 3), (-2, -3, 0, 0, 1, 0)],
    "X": [(4, 5, 6, 1, 2, 3), (-2, -3, 0, 0, 1, 0)],
    "S": [(1, 2, 3, 4, 2, 3, 1, 5, 3, 4, 5, 3, 0.5, 0, 1, 0), (-1, -2, 0, -3, -4, 0, -5, -6, 0, -7, -8, 0, 0, 0, 0, 1)],
    "F": [(1, 2, 3, 4, 2, 3, 1, 5, 3, 4, 5, 3, 5), (-1, -2, 0, -3, -4, 0, -5, -6, 0, -7, -8, 0, 0)],
    "L": [(1, 2, 3, 4, 5, 6, 0.5, 0, 1, 0), (-1, -2, 0, 3, 4, 0, 0, 0, 0, 1)],
    "P": [(11, 12, 13, 0.75, 1, 0, 0, 0.375), (-11, -12, 0, 0, 0, 0, 1, 0)],
    "C": [(21, 22, 23, 4.5, 1.25, 0, 1, 0), (-21, -22, 0, 2.5, 0, 0, 0, 1)],
    "A": [(31, 32, 33, 5.5, 1.5, 1, 0, 0, 0.375, 2.25),
          (-31, -32, 0, 3.5, 0, 0, 0, 1, 0, 1.25)],
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([args.writer, directory], check=True)
        subprocess.run([args.writer, directory, "--legacy-boundaries"], check=True)
        for version in VERSIONS:
            path = Path(directory) / (version + ".dwg")
            if path.read_bytes()[:6] != version.encode():
                raise ValueError(f"wrong DWG version: {version}")
            compare(native_geometry(args.reader, path), EXPECTED, version, COUNTS)
            if args.dwgread:
                compare(libredwg_geometry(args.dwgread, path), EXPECTED,
                        version + " LibreDWG", COUNTS)
    print("Six DWG versions: default and explicit basic geometry match"
          + (" LibreDWG" if args.dwgread else " libdxfrw readback"))


if __name__ == "__main__":
    main()
