#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare typed XRECORD payloads with LibreDWG's independent JSON reader."""
import argparse
import json
import math
import subprocess


def handle_summary(executable, path):
    result = subprocess.run([executable, "--handle-summary", str(path)], check=True,
                            capture_output=True, timeout=90, text=True)
    records = set()
    tagged = trailing = 0
    for line in result.stdout.splitlines():
        fields = line.split()
        if len(fields) != 4 or fields[0] != "H":
            raise ValueError(f"invalid handle summary {line!r}")
        handle, tags, tail = map(int, fields[1:])
        if handle <= 0 or handle in records or tags < 0 or tail < 0:
            raise ValueError(f"invalid handle summary {line!r}")
        records.add(handle)
        tagged += tags
        trailing += tail
    if not records:
        raise ValueError(f"{path}: no XRECORDs")
    return len(records), tagged, trailing


def read_probe(executable, path):
    result = subprocess.run([executable, str(path)], check=True,
                            capture_output=True, timeout=90)
    records = {}
    current = None
    for line in result.stdout.decode("ascii").splitlines():
        fields = line.split(" ", 3)
        if fields[0] == "X":
            _, handle, parent, cloning, raw, count = line.split()
            handle = int(handle)
            if handle in records:
                raise ValueError(f"duplicate XRECORD {handle:x}")
            current = {"parent": int(parent), "cloning": int(cloning),
                       "raw": bool(int(raw)), "count": int(count), "values": []}
            records[handle] = current
        elif fields[0] == "V" and current is not None and len(fields) == 4:
            current["values"].append((int(fields[1]), int(fields[2]), fields[3]))
        else:
            raise ValueError(f"invalid probe line {line!r}")
    if any(r["count"] != len(r["values"]) for r in records.values()):
        raise ValueError("probe value count mismatch")
    return records


def expected_kind(code, value):
    if isinstance(value, str):
        return 5 if 310 <= code <= 319 or code == 1004 else 0
    if isinstance(value, list):
        return 4
    if isinstance(value, float):
        return 3
    if isinstance(value, int):
        is_handle = (5 == code or 105 == code or 1005 == code
                     or 320 <= code <= 369 or 390 <= code <= 399
                     or 480 <= code <= 481)
        return 2 if is_handle or 160 <= code <= 169 else 1
    raise ValueError(f"unsupported oracle value for code {code}")


def equal_value(kind, payload, expected):
    if kind == 0:  # STRING
        return bytes.fromhex(payload).decode("utf-8") == expected
    if kind == 5:  # BINARY
        return bytes.fromhex(payload) == bytes.fromhex(expected)
    if kind in (1, 2):  # INTEGER, INTEGER64
        return int(payload) == expected
    if kind == 3:  # DOUBLE
        return math.isclose(float(payload), expected, rel_tol=1e-12, abs_tol=1e-12)
    if kind == 4:  # COORD
        values = [float(x) for x in payload.split(",")]
        return len(values) == len(expected) == 3 and all(
            math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-12)
            for a, b in zip(values, expected))
    return False


def compare(actual, objects):
    expected = {}
    for obj in objects:
        if obj.get("object") != "XRECORD":
            continue
        handle = obj["handle"][-1]
        if handle in expected:
            raise ValueError(f"duplicate oracle XRECORD {handle:x}")
        expected[handle] = obj
    if actual.keys() != expected.keys():
        raise ValueError("XRECORD identities differ")
    checked = opaque = values = 0
    for handle, obj in expected.items():
        got = actual[handle]
        if (got["parent"] != obj.get("ownerhandle", [0])[-1]
                or got["cloning"] != obj.get("cloning", 0)):
            raise ValueError(f"XRECORD {handle:x}: header differs")
        if got["raw"]:
            # Opaque replay does not establish typed payload equivalence.
            opaque += 1
            continue
        entries = obj.get("xdata", [])
        if got["count"] != len(entries):
            raise ValueError(f"XRECORD {handle:x}: value count differs")
        for (code, kind, payload), (expected_code, value) in zip(got["values"], entries):
            if (code != expected_code or kind != expected_kind(code, value)
                    or not equal_value(kind, payload, value)):
                raise ValueError(f"XRECORD {handle:x}: value differs at index {values}, code {code}")
            values += 1
        checked += 1
    return checked, opaque, values


def check_comparator():
    actual = {12: {"parent": 4, "cloning": 1, "raw": False, "count": 3,
                   "values": [(70, 1, "-123"), (1, 0, "6869"), (310, 5, "00ff")]}}
    oracle = [{"object": "XRECORD", "handle": [0, 1, 12],
               "ownerhandle": [4, 0, 4], "cloning": 1,
               "xdata": [[70, -123], [1, "hi"], [310, "00FF"]]}]
    if compare(actual, oracle) != (1, 0, 3):
        raise ValueError("valid comparator control failed")
    for field, value in (("cloning", 2), ("xdata", [[1, "hi"]]),
                         ("xdata", [[70, -122], [1, "hi"], [310, "00FF"]]),
                         ("xdata", [[70, -123], [310, "00FF"], [1, "hi"]])):
        try:
            compare(actual, [dict(oracle[0], **{field: value})])
        except ValueError:
            continue
        raise ValueError(f"comparator accepted changed {field}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--handle-summary", action="store_true")
    parser.add_argument("--expect-summary", nargs=3, type=int,
                        metavar=("RECORDS", "TAGGED", "TRAILING"))
    parser.add_argument("files", nargs="+")
    args = parser.parse_args()
    if args.handle_summary:
        if args.expect_summary and len(args.files) != 1:
            parser.error("--expect-summary requires exactly one file")
        for path in args.files:
            summary = handle_summary(args.probe, path)
            if args.expect_summary and tuple(args.expect_summary) != summary:
                raise ValueError(f"{path}: unexpected handle summary {summary}")
            print(json.dumps(dict(file=path, records=summary[0],
                                  tagged=summary[1], trailing=summary[2])))
        return
    if not args.dwgread or args.expect_summary:
        parser.error("--dwgread is required for comparison and --expect-summary requires --handle-summary")
    check_comparator()
    for path in args.files:
        result = subprocess.run([args.dwgread, "-O", "minJSON", path],
                                check=True, capture_output=True, timeout=90)
        checked, opaque, values = compare(
            read_probe(args.probe, path), json.loads(result.stdout)["OBJECTS"])
        if not checked:
            raise ValueError(f"{path}: no comparable XRECORDs")
        print(f"{path}: {checked} matched, {opaque} opaque, {values} values")


if __name__ == "__main__":
    main()
