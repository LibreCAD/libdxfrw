#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare ordered typed SORTENTSTABLE fields against LibreDWG."""
import argparse
import json
import subprocess


def read_probe(executable, path):
    result = subprocess.run([executable, path], check=True, capture_output=True, timeout=90)
    records = {}
    for line in result.stdout.splitlines():
        values = list(map(int, line.split()))
        handle, parent, block, complete, count = values[:5]
        if count < 0 or len(values) < 6 + count or handle in records:
            raise ValueError("invalid or duplicate SORTENTSTABLE")
        sorts = values[5:5 + count]
        n = values[5 + count]
        entities = values[6 + count:]
        if n != len(entities):
            raise ValueError("invalid SORTENTSTABLE entity count")
        records[handle] = (parent, block, complete, sorts, entities)
    return records


def compare(actual, objects):
    expected = {}
    for obj in objects:
        if obj.get("object") != "SORTENTSTABLE":
            continue
        handle = obj["handle"][-1]
        if handle in expected:
            raise ValueError(f"duplicate oracle SORTENTSTABLE {handle:x}")
        expected[handle] = (
            obj.get("ownerhandle", [0])[-1], obj["block_owner"][-1], 1,
            [h[-1] for h in obj.get("sort_ents", [])],
            [h[-1] for h in obj.get("ents", [])],
        )
    if actual.keys() != expected.keys():
        raise ValueError("SORTENTSTABLE identities differ")
    for handle, fields in expected.items():
        if actual[handle] != fields:
            raise ValueError(f"SORTENTSTABLE {handle:x}: fields differ")
    return len(expected)


def check_comparator():
    actual = {12: (4, 5, 1, [8, 7], [6, 9])}
    obj = {"object": "SORTENTSTABLE", "handle": [0, 1, 12],
           "ownerhandle": [4, 0, 4], "block_owner": [4, 0, 5],
           "sort_ents": [[0, 0, 8], [0, 0, 7]], "ents": [[4, 0, 6], [4, 0, 9]]}
    if compare(actual, [obj]) != 1:
        raise ValueError("valid comparator control failed")
    for field, value in (("ownerhandle", [4, 0, 3]), ("block_owner", [4, 0, 3]),
                         ("sort_ents", list(reversed(obj["sort_ents"]))),
                         ("ents", list(reversed(obj["ents"])))):
        try:
            compare(actual, [dict(obj, **{field: value})])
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
            raise ValueError(f"{path}: no comparable SORTENTSTABLE records")
        print(f"{path}: {count} matched")


if __name__ == "__main__":
    main()
