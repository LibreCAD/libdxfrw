#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare typed SCALE fields against LibreDWG."""
import argparse
import json
import math
import subprocess


def read_probe(executable, path):
    result = subprocess.run([executable, path], check=True, capture_output=True, timeout=90)
    records = {}
    for line in result.stdout.decode("ascii").splitlines():
        handle, parent, flag, paper, drawing, unit, name = line.split(" ", 6)
        handle = int(handle)
        if handle in records:
            raise ValueError(f"duplicate SCALE {handle:x}")
        records[handle] = (int(parent), int(flag), float(paper), float(drawing),
                           int(unit), bytes.fromhex(name).decode("utf-8"))
    return records


def compare(actual, objects):
    expected = {}
    for obj in objects:
        if obj.get("object") != "SCALE":
            continue
        handle = obj["handle"][-1]
        if handle in expected:
            raise ValueError(f"duplicate oracle SCALE {handle:x}")
        expected[handle] = obj
    if actual.keys() != expected.keys():
        raise ValueError("SCALE identities differ")
    for handle, obj in expected.items():
        parent, flag, paper, drawing, unit, name = actual[handle]
        if (parent != obj.get("ownerhandle", [0])[-1] or flag != obj.get("flag", 0)
                or unit != obj["is_unit_scale"] or name != obj["name"]
                or not math.isclose(paper, obj["paper_units"], rel_tol=1e-12)
                or not math.isclose(drawing, obj["drawing_units"], rel_tol=1e-12)):
            raise ValueError(f"SCALE {handle:x}: fields differ")
    return len(expected)


def check_comparator():
    actual = {12: (4, 0, 1.0, 2.0, 0, "test")}
    oracle = [{"object": "SCALE", "handle": [0, 1, 12], "ownerhandle": [4, 0, 4],
               "flag": 0, "paper_units": 1.0, "drawing_units": 2.0,
               "is_unit_scale": 0, "name": "test"}]
    if compare(actual, oracle) != 1:
        raise ValueError("valid comparator control failed")
    for field, value in (("flag", 1), ("paper_units", 2.0), ("name", "other")):
        try:
            compare(actual, [dict(oracle[0], **{field: value})])
        except ValueError:
            continue
        raise ValueError(f"comparator accepted changed {field}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("files", nargs="+")
    args = parser.parse_args()
    check_comparator()
    for path in args.files:
        result = subprocess.run([args.dwgread, "-O", "minJSON", path],
                                check=True, capture_output=True, timeout=90)
        count = compare(read_probe(args.probe, path), json.loads(result.stdout)["OBJECTS"])
        if not count:
            raise ValueError(f"{path}: no comparable SCALE records")
        print(f"{path}: {count} matched")


if __name__ == "__main__":
    main()
