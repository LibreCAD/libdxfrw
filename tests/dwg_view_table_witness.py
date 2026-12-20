#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare selected VIEW and VPORT source fields with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import shlex

from acadsharp_witness import SHA256
from dwg_class_witness import run


def handle(value):
    return value[-1] if value else 0


def reference(obj):
    # LibreDWG exposes the four stored bits in wire order. ODA 20.4.60
    # maps them to DXF bits 0, 1, 2 and the inverse of bit 4.
    raw = obj["VIEWMODE"]
    mode = ((raw >> 3) & 1) | (((raw >> 2) & 1) << 1) | (((raw >> 1) & 1) << 2)
    mode |= 0 if raw & 1 else 16
    if obj["object"] == "VPORT" and obj["UCSFOLLOW"]:
        mode |= 8
    width = obj["aspect_ratio"] if obj["object"] == "VPORT" else obj["view_width"]
    return [*obj["VIEWCTR"], 0, *obj["view_target"], *obj["VIEWDIR"],
            obj["VIEWSIZE"], width, obj["LENSLENGTH"], obj["FRONTZ"],
            obj["BACKZ"], math.degrees(obj["VIEWTWIST"]), mode, obj["render_mode"]]


def compare(path, reader, dwgread):
    rows = [shlex.split(line) for line in run([reader, "--views", str(path)]).splitlines()]
    objects = json.loads(run([dwgread, "-O", "JSON", str(path)]))["OBJECTS"]
    expected = {(obj["object"], handle(obj["handle"])): obj for obj in objects
                if obj.get("object") in ("VIEW", "VPORT")}
    if len(rows) != 2 or len(expected) != 2 or {r[0] for r in rows} != {"VIEW", "VPORT"}:
        raise ValueError(f"{path}: unexpected view table count")
    seen = set()
    for kind, key, owner, name, *values in rows:
        identity = (kind, int(key))
        if identity in seen or identity not in expected:
            raise ValueError(f"{path}: duplicate or missing {identity}")
        seen.add(identity)
        obj = expected[identity]
        if int(owner) != handle(obj["ownerhandle"]) or name != obj["name"]:
            raise ValueError(f"{path}: identity mismatch for {identity}")
        actual, wanted = list(map(float, values)), reference(obj)
        if len(actual) != len(wanted) or any(
                not math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-10)
                for a, b in zip(actual, wanted)):
            raise ValueError(f"{path}: {identity} fields differ: {actual} != {wanted}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--dir", type=Path, required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    for version, (digest, _) in SHA256.items():
        path = args.dir / (version + ".dwg")
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"{path}: unrecognized source hash")
        compare(path, args.reader, args.dwgread)
    print(f"{len(SHA256)} pinned files: VIEW and VPORT fields match LibreDWG")


if __name__ == "__main__":
    main()
