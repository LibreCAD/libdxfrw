#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare typed DICTIONARYVAR fields against LibreDWG."""
import argparse
import json
import subprocess


def read_probe(executable, path):
    result = subprocess.run([executable, path], check=True, capture_output=True, timeout=90)
    records = {}
    for line in result.stdout.decode("ascii").splitlines():
        handle, parent, schema, value = line.split(" ", 3)
        handle = int(handle)
        if handle in records:
            raise ValueError(f"duplicate DICTIONARYVAR {handle:x}")
        records[handle] = int(parent), int(schema), bytes.fromhex(value).decode("utf-8")
    return records


def compare(actual, objects):
    expected = {}
    for obj in objects:
        if obj.get("object") != "DICTIONARYVAR":
            continue
        handle = obj["handle"][-1]
        if handle in expected:
            raise ValueError(f"duplicate oracle DICTIONARYVAR {handle:x}")
        expected[handle] = obj
    if actual.keys() != expected.keys():
        raise ValueError("DICTIONARYVAR identities differ")
    for handle, obj in expected.items():
        if actual[handle] != (obj.get("ownerhandle", [0])[-1], obj["schema"], obj["strvalue"]):
            raise ValueError(f"DICTIONARYVAR {handle:x}: fields differ")
    return len(expected)


def check_comparator():
    actual = {12: (4, 0, "value")}
    oracle = [{"object": "DICTIONARYVAR", "handle": [0, 1, 12],
               "ownerhandle": [4, 0, 4], "schema": 0, "strvalue": "value"}]
    if compare(actual, oracle) != 1:
        raise ValueError("valid comparator control failed")
    for field, value in (("schema", 1), ("strvalue", "other"), ("ownerhandle", [4, 0, 5])):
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
            raise ValueError(f"{path}: no comparable DICTIONARYVAR records")
        print(f"{path}: {count} matched")


if __name__ == "__main__":
    main()
