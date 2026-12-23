#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded VIEW/VPORT DXF fields, table ownership and independent input."""
import argparse
from pathlib import Path
import subprocess
import tempfile

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
VALUES = [20, 10, 1, 2, 0, 0, 0, 1, 3, 4, 5, 50, .25, 100, 30, 5, 1,
          3, 2.5, 7, 8, 9, 1, 0, 0, 0, 1, 0]


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, timeout=120).stdout.decode()


def read(probe, path, expected_handles=None):
    rows = {}
    for line in run(probe, "--read", str(path)).splitlines():
        kind, name, handle, owner, *values = line.split("\t")
        assert kind not in rows and name == {"VIEW": "PROFILE_VIEW", "VPORT": "*ACTIVE"}[kind]
        assert int(handle) and int(owner) == {"VIEW": 6, "VPORT": 8}[kind]
        assert list(map(float, values)) == VALUES, (kind, values)
        rows[kind] = int(handle)
    assert set(rows) == {"VIEW", "VPORT"}
    if expected_handles:
        assert rows == expected_handles
    return rows


def records(path):
    lines = path.read_text(encoding="ascii").splitlines()
    assert len(lines) % 2 == 0
    pairs = [(int(lines[i]), lines[i + 1].strip()) for i in range(0, len(lines), 2)]
    result = {}
    for i, (code, value) in enumerate(pairs):
        if code != 0 or value not in ("VIEW", "VPORT"):
            continue
        end = i + 1
        while end < len(pairs) and pairs[end][0] != 0:
            end += 1
        tags = dict(pairs[i + 1:end])
        if 2 in tags and tags[2] in ("PROFILE_VIEW", "*ACTIVE"):
            assert value not in result
            result[value] = tags
    return result


def check_tags(path, handles):
    rows = records(path)
    assert set(rows) == {"VIEW", "VPORT"}
    for kind, tags in rows.items():
        assert int(tags[5], 16) == handles[kind]
        assert int(tags[330], 16) == {"VIEW": 6, "VPORT": 8}[kind]
        common = {42: 50, 43: .25, 44: 100, 71: 5, 79: 3, 146: 2.5,
                  110: 7, 120: 8, 130: 9, 111: 1, 121: 0, 131: 0,
                  112: 0, 122: 1, 132: 0}
        specific = ({40: 10, 41: 20, 10: 1, 20: 2, 11: 0, 21: 0, 31: 1,
                     12: 3, 22: 4, 32: 5, 50: 30, 72: 1} if kind == "VIEW" else
                    {40: 10, 41: 2, 12: 1, 22: 2, 16: 0, 26: 0, 36: 1,
                     17: 3, 27: 4, 37: 5, 51: 30, 65: 1})
        for code, value in {**common, **specific}.items():
            assert float(tags[code]) == value, (kind, code, tags[code], value)


def independent_input(path, version):
    pairs = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, version),
             (0, "ENDSEC"), (0, "SECTION"), (2, "TABLES")]
    shared = [(42, 50), (43, .25), (44, 100), (71, 5), (79, 3), (146, 2.5),
              (110, 7), (120, 8), (130, 9), (111, 1), (121, 0), (131, 0),
              (112, 0), (122, 1), (132, 0)]
    for kind, name, owner, handle, fields in (
        ("VIEW", "PROFILE_VIEW", "6", "E1",
         [(40, 10), (41, 20), (10, 1), (20, 2), (11, 0), (21, 0), (31, 1),
          (12, 3), (22, 4), (32, 5), (50, 30), (72, 1)]),
        ("VPORT", "*ACTIVE", "8", "E2",
         [(40, 10), (41, 2), (12, 1), (22, 2), (16, 0), (26, 0), (36, 1),
          (17, 3), (27, 4), (37, 5), (51, 30), (65, 1)])):
        pairs += [(0, "TABLE"), (2, kind), (5, owner), (330, "0"), (70, 1),
                  (0, kind), (5, handle), (330, owner), (100, "AcDbSymbolTableRecord"),
                  (100, "AcDbViewTableRecord" if kind == "VIEW" else "AcDbViewportTableRecord"),
                  (2, name), (70, 0), *fields, *shared, (0, "ENDTAB")]
    pairs += [(0, "ENDSEC"), (0, "EOF")]
    path.write_text("".join(f"{code:3d}\n{value}\n" for code, value in pairs), encoding="ascii")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-view-profile-") as directory:
        root = Path(directory)
        for version in VERSIONS:
            source = root / (version + "-source.dxf")
            independent_input(source, version)
            read(args.probe, source, {"VIEW": 0xE1, "VPORT": 0xE2})
            for encoding in ("ascii", "binary"):
                path = root / (version + "-" + encoding + ".dxf")
                run(args.probe, "--write", str(path), version, encoding)
                handles = read(args.probe, path)
                if encoding == "ascii":
                    check_tags(path, handles)
    print("Six VIEW/VPORT versions: independent input, ASCII tags and binary callbacks match")


if __name__ == "__main__":
    main()
