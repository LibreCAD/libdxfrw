#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check generated layer fields in six DWG versions and optional LibreDWG."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from dwg_layer_witness import capture, compare, reference

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
EXPECTED = {
    "0": (0, 7, -1, 0xC3, 1, 31),
    "WitnessDefault": (0, 7, -1, 0xC3, 1, 31),
    "WitnessExplicit": (7, 5, -1, 0xC3, 0, 7),
}


def check_fields(rows, path):
    names = {}
    for name, flags, color, rgb, method, plot, weight, owner, xref, ltype, style, material in rows.values():
        if name in names or not owner or xref or not ltype or style or material:
            raise ValueError(f"{path}: invalid layer links for {name}")
        names[name] = (flags & 7, color, rgb, method, plot, weight)
    if names != EXPECTED:
        raise ValueError(f"{path}: layer fields {names!r} != {EXPECTED!r}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-layer-") as directory:
        subprocess.run([args.writer, directory], check=True, timeout=60)
        for version in VERSIONS:
            path = Path(directory) / (version + ".dwg")
            with path.open("rb") as stream:
                if stream.read(6) != version.encode("ascii"):
                    raise ValueError(f"{path}: wrong version")
            actual = capture(args.reader, path)
            check_fields(actual, path)
            if args.dwgread:
                compare(actual, reference(path, args.dwgread), len(EXPECTED), path)
    print("Six versions: default and explicit layer fields match"
          + (" LibreDWG" if args.dwgread else ""))


if __name__ == "__main__":
    main()
