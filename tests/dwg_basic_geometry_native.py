#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check native ODA resaves of basic DWG geometry with LibreDWG."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from dwg_basic_geometry_witness import compare, libredwg_geometry
from dwg_basic_geometry_writer import COUNTS, EXPECTED, VERSIONS


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda-converter", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        incoming, outgoing = (Path(directory) / name for name in ("input", "output"))
        incoming.mkdir()
        outgoing.mkdir()
        subprocess.run([args.writer, str(incoming)], check=True, timeout=90)
        subprocess.run([args.writer, str(incoming), "--legacy-chain"], check=True, timeout=90)
        subprocess.run([args.oda_converter, str(incoming), str(outgoing), "ACAD2018",
                        "DWG", "0", "0", "*.dwg"], check=True, timeout=180,
                       capture_output=True)
        for version in VERSIONS:
            path = outgoing / (version + ".dwg")
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected {version}")
            if version == "AC1015":
                # Only LINE, CIRCLE and ARC have an explicitly planned legacy
                # model-space chain in this profile.
                counts = {kind: int(kind in "LCA") for kind in COUNTS}
                expected = {kind: EXPECTED[kind][:counts[kind]] for kind in COUNTS}
            else:
                counts, expected = COUNTS, EXPECTED
            compare(libredwg_geometry(args.dwgread, path), expected,
                    version + " ODA resave", counts)
            print(version, "ODA geometry matches")


if __name__ == "__main__":
    main()
