#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check native ODA resaves of basic DWG geometry with LibreDWG."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

from dwg_basic_geometry_witness import compare, libredwg_geometry
from dwg_basic_geometry_writer import COUNTS, EXPECTED, VERSIONS


def check_owners(reader, path, profile):
    objects = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    records = [o for o in objects if o.get("entity") == "LINE"]
    blocks = [o for o in objects if o.get("object") == "BLOCK_HEADER"]
    lines = {o["handle"][-1]: o for o in records}
    owners = {o["name"]: [lines[h[-1]]["start"][0] for h in o.get("entities", [])]
              for o in blocks}
    expected = {"*Model_Space": [1], "*Paper_Space": []}
    if profile in ("mixed", "auto"):
        expected = {"*Model_Space": [1, 2], "*Paper_Space": [3, 4], "BOUNDARY": [5]}
    if profile == "auto":
        expected["OTHER"] = [6]
    if (owners != expected or len(blocks) != len(owners) or len(records) != len(lines)
            or len(lines) != sum(map(len, expected.values()))
            or any(o["start"][1:] != [2, 3] or o["end"] != [4, 5, 6] for o in lines.values())):
        raise ValueError(f"{profile} owner or geometry mismatch: {owners}")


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
        (incoming / "AC1015.dwg").rename(incoming / "default.dwg")
        subprocess.run([args.writer, str(incoming), "--legacy-boundaries"], check=True, timeout=90)
        subprocess.run([args.writer, str(incoming), "--legacy-chain"], check=True, timeout=90)
        subprocess.run([args.oda_converter, str(incoming), str(outgoing), "ACAD2018",
                        "DWG", "0", "0", "*.dwg"], check=True, timeout=180,
                       capture_output=True)
        for version in (*VERSIONS, "default", "single", "mixed", "auto", "retry", "seed", "object"):
            path = outgoing / (version + ".dwg")
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected {version}")
            if version in VERSIONS or version == "default":
                compare(libredwg_geometry(args.dwgread, path), EXPECTED,
                        version + " ODA resave", COUNTS)
            else:
                check_owners(args.dwgread, path, version)
            print(version, "ODA geometry matches")


if __name__ == "__main__":
    main()
