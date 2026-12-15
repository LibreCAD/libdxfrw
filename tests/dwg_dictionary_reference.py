#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare dictionary fields with LibreDWG JSON on pinned or supplied DWGs."""
import argparse
import json
from pathlib import Path
import subprocess


class JsonObject(dict):
    def __init__(self, pairs):
        super().__init__(pairs)
        self.duplicate_keys = len(self) != len(pairs)


def read_probe(executable, path):
    result = subprocess.run([executable, str(path)], check=True,
                            capture_output=True, timeout=90)
    dictionaries = {}
    current = None
    for line in result.stdout.decode("ascii").splitlines():
        fields = line.split(" ")
        if fields[0] == "D" and len(fields) == 6:
            handle, parent, cloning, hard, count = map(int, fields[1:])
            if handle in dictionaries:
                raise ValueError(f"duplicate dictionary {handle:x}")
            current = {"parent": parent, "cloning": cloning, "hard": hard,
                       "count": count, "items": {}}
            dictionaries[handle] = current
        elif fields[0] == "E" and len(fields) == 3 and current is not None:
            target = int(fields[1])
            name = bytes.fromhex(fields[2]).decode("utf-8")
            if name in current["items"]:
                raise ValueError(f"duplicate entry name {name!r}")
            current["items"][name] = target
        else:
            raise ValueError(f"invalid probe line {line!r}")
    if any(d["count"] != len(d["items"]) for d in dictionaries.values()):
        raise ValueError("probe entry count mismatch")
    return dictionaries


def compare(actual, objects):
    expected = {}
    for obj in objects:
        if obj.get("object") != "DICTIONARY":
            continue
        handle = obj["handle"][-1]
        if handle in expected:
            raise ValueError(f"duplicate oracle dictionary {handle:x}")
        expected[handle] = obj
    if actual.keys() != expected.keys():
        raise ValueError("dictionary identities differ")
    checked, incomplete = 0, 0
    for handle, obj in expected.items():
        got = actual[handle]
        if (got["parent"] != obj.get("ownerhandle", [0])[-1]
                or got["cloning"] != obj.get("cloning", 0)
                or got["hard"] != obj.get("is_hardowner", 0)
                or got["count"] != obj["numitems"]):
            raise ValueError(f"dictionary {handle:x}: header differs")
        items = obj.get("items", {})
        # Some LibreDWG versions omit names from JSON even when numitems is
        # nonzero. Such a record cannot qualify its entries.
        if getattr(items, "duplicate_keys", False) or len(items) != obj["numitems"]:
            incomplete += 1
            continue
        if got["items"] != {name: ref[-1] for name, ref in items.items()}:
            raise ValueError(f"dictionary {handle:x}: entries differ")
        checked += 1
    return checked, incomplete


def check_comparator():
    actual = {12: {"parent": 0, "cloning": 1, "hard": 0,
                   "count": 1, "items": {"child": 13}}}
    oracle = [{"object": "DICTIONARY", "handle": [0, 1, 12],
               "ownerhandle": [4, 0, 0], "cloning": 1,
               "is_hardowner": 0, "numitems": 1, "items": {"child": [2, 1, 13]}}]
    if compare(actual, oracle) != (1, 0):
        raise ValueError("valid comparator control failed")
    for field, value in (("cloning", 2), ("numitems", 2), ("items", {"child": [2, 1, 14]})):
        changed = [dict(oracle[0], **{field: value})]
        try:
            compare(actual, changed)
        except ValueError:
            continue
        raise ValueError(f"comparator accepted changed {field}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("files", nargs="+", type=Path)
    args = parser.parse_args()
    check_comparator()
    for path in args.files:
        result = subprocess.run([args.dwgread, "-O", "minJSON", str(path)],
                                check=True, capture_output=True, timeout=90)
        objects = json.loads(result.stdout, object_pairs_hook=JsonObject)["OBJECTS"]
        checked, incomplete = compare(read_probe(args.probe, path), objects)
        if not checked:
            raise ValueError(f"{path.name}: no comparable dictionaries")
        print(f"{path.name}: {checked} matched, {incomplete} incomplete oracle records")


if __name__ == "__main__":
    main()
