#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare the pinned AC1024 LAYER tables with LibreDWG JSON."""
import argparse
import json
from pathlib import Path

from dwg_class_witness import WITNESSES, find_witnesses, run


def handle(value):
    return (value[-1] if len(value) == 4 else value[2]) if value else 0


def capture(reader, path):
    result = {}
    for line in run([reader, "--layers", str(path)]).splitlines():
        fields = line.split("\t")
        if len(fields) != 13:
            raise ValueError(f"{path}: malformed layer row")
        key = int(fields[0])
        if key in result:
            raise ValueError(f"{path}: duplicate layer handle {key}")
        result[key] = (bytes.fromhex(fields[1]).decode("utf-8"), *map(int, fields[2:]))
    return result


def reference(path, dwgread):
    result = {}
    with path.open("rb") as stream:
        version = stream.read(6)
    objects = json.loads(run([dwgread, "-O", "JSON", str(path)]))["OBJECTS"]
    for obj in objects:
        if obj.get("object") != "LAYER":
            continue
        key = handle(obj["handle"])
        if key in result:
            raise ValueError(f"{path}: duplicate reference layer {key}")
        cmc = obj["color"]
        if isinstance(cmc, int):
            raw = 0xC3000000 | cmc
        else:
            raw = int(cmc["rgb"], 16)
        method = raw >> 24
        if method not in (0xC2, 0xC3):
            raise ValueError(f"{path}: unqualified color method {method}")
        flags = obj["flag0"]
        color = 256 if method == 0xC2 else raw & 0xFF
        if flags & 2 and color > 0:
            color = -color
        if version > b"AC1018":
            xref_flags = 64 | (16 if obj.get("is_xref_resolved") == 256 else 0)
        else:
            xref_flags = (64 if obj.get("is_xref_ref") else 0) | (
                16 if obj.get("is_xref_dep") else 0)
        public_flags = xref_flags | (flags & 1) | ((flags >> 1) & 6)
        result[key] = (obj["name"], public_flags, color,
                       raw & 0xFFFFFF if method == 0xC2 else -1, method,
                       (flags >> 4) & 1, obj["linewt"], handle(obj.get("ownerhandle")),
                       handle(obj.get("xref")), handle(obj.get("ltype")),
                       handle(obj.get("plotstyle")), handle(obj.get("material")))
    return result


def compare(actual, expected, count, path):
    if len(actual) != count or len(expected) != count or actual.keys() != expected.keys():
        raise ValueError(f"{path}: layer count or handles differ")
    for key in expected:
        if actual[key] != expected[key]:
            raise ValueError(f"{path}: layer {key}: {actual[key]!r} != {expected[key]!r}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--dir", type=Path, required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    paths = find_witnesses(args.dir)
    for digest, (_, count) in WITNESSES.items():
        path = paths[digest]
        compare(capture(args.reader, path), reference(path, args.dwgread), count, path)
    print(f"{len(paths)} AC1024 files, {sum(v[1] for v in WITNESSES.values())} "
          "layer records match LibreDWG")


if __name__ == "__main__":
    main()
