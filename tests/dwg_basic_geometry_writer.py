#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check generated basic geometry DWG files with independent field values."""
import argparse
import json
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


def check_legacy_links(reader, path):
    """Check the same physical identities before and after native resaves."""
    if path.with_suffix(".dwg.err").exists():
        raise ValueError(f"native resave reported an error in {path}")
    records = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    block, = [o for o in records if o.get("object") == "BLOCK_HEADER" and o["name"] == "*Model_Space"]
    entities = [o for o in records if o.get("entity") not in (None, "BLOCK", "ENDBLK")]
    by_handle = {o["handle"][-1]: o for o in entities}

    def chain(owner, field, handles):
        if "first_" + field in owner:
            if (owner["first_" + field][-1], owner["last_" + field][-1]) != tuple(handles):
                raise ValueError(f"wrong {field} boundaries in {path}")
            for h, prev, nxt in ((handles[0], 0, handles[1]), (handles[1], handles[0], 0)):
                row = by_handle[h]
                if (row["prev_entity"][-1], row["next_entity"][-1]) != (prev, nxt):
                    raise ValueError(f"wrong neighbors at {h:X} in {path}")
        elif [h[-1] for h in owner["entities" if field == "entity" else field]] != handles:
            raise ValueError(f"wrong {field} membership in {path}")

    custom = path.stem == "custom"
    members = [0x201, 0x301] if custom else [0x301, 0x305]
    chain(block, "entity", members)
    expected = set(members)
    if custom:
        if by_handle[0x201]["entity"] not in ("RTEXT", "PROXY_ENTITY"):
            raise ValueError(f"missing RTEXT identity in {path}")
    else:
        parent = by_handle[0x301]
        chain(parent, "vertex", [0x302, 0x303])
        if parent["entity"] != "POLYLINE_2D" or parent["seqend"][-1] != 0x304:
            raise ValueError(f"wrong compound parent in {path}")
        for handle, point in ((0x302, [1, 2, 0]), (0x303, [3, 4, 0]), (0x304, None)):
            row = by_handle[handle]
            if (row["entity"] != ("VERTEX_2D" if point else "SEQEND")
                    or row["ownerhandle"][-1] != 0x301 or row.get("point") != point):
                raise ValueError(f"wrong child at {handle:X} in {path}")
            expected.add(handle)
    line = by_handle[members[-1]]
    if (set(by_handle) != expected or len(entities) != len(expected)
            or line["entity"] != "LINE" or line["start"] != [1, 2, 3] or line["end"] != [4, 5, 6]):
        raise ValueError(f"missing, duplicate or changed entity in {path}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([args.writer, directory], check=True)
        subprocess.run([args.writer, directory, "--legacy-boundaries"], check=True)
        if args.dwgread:
            for name in ("chain", "custom"):
                check_legacy_links(args.dwgread, Path(directory) / (name + ".dwg"))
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
