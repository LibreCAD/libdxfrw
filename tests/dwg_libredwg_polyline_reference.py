#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare one pinned LibreDWG corpus polyline with its property dump."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess

from dwg_basic_geometry_witness import compare_polyline, compare_polylines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--dir", required=True, type=Path)
    args = parser.parse_args()
    manifest = json.loads((Path(__file__).resolve().parents[1]
        / "docs/research/pr106-libredwg-2018-polyline-witness.json").read_text())
    expected = {"2018/Polyline.dwg", "2018/Polyline.txt", "2018/Dynblocks.dwg"}
    if len(manifest["files"]) != len(expected) or {row["file"] for row in manifest["files"]} != expected:
        raise ValueError("unexpected witness inventory")
    for row in manifest["files"]:
        path = args.dir / row["file"]
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != row["sha256"]:
            raise ValueError(f"{path}: hash differs")
        if path.suffix == ".dwg" and data[:6] != b"AC1032":
            raise ValueError(f"{path}: version differs")
    dwg = args.dir / "2018/Polyline.dwg"
    dump = (args.dir / "2018/Polyline.txt").read_text()
    compare_polyline(args.reader, args.dwgread, dwg)
    objects = json.loads(subprocess.check_output(
        [args.dwgread, "-O", "JSON", str(dwg)], stderr=subprocess.PIPE,
        timeout=90))["OBJECTS"]
    poly, = (obj for obj in objects if obj.get("entity") == "LWPOLYLINE")

    def prop(name):
        match = re.search(r"(?m)^;   " + re.escape(name) + r" = (.+)$", dump)
        if not match:
            raise ValueError(f"missing property: {name}")
        return match.group(1)

    if (prop("ObjectName (RO)") != '"AcDbPolyline"'
            or prop("Handle (RO)").strip('"').upper() != format(poly["handle"][-1], "X")
            or int(prop("Closed")) != bool(poly["flag"] & 1)
            or int(prop("LinetypeGeneration")) != bool(poly["flag"] & 128)):
        raise ValueError("property identity or flags differ")
    for key, field in (("ConstantWidth", "const_width"), ("Elevation", "elevation"),
                       ("Thickness", "thickness")):
        if not math.isclose(float(prop(key)), poly.get(field, 0), rel_tol=1e-5, abs_tol=1e-5):
            raise ValueError(f"property differs: {key}")
    normal = tuple(map(float, prop("Extrusion").strip("()").split()))
    if normal != tuple(poly.get("extrusion", (0, 0, 1))):
        raise ValueError("extrusion differs")
    coords = tuple(map(float, prop("Coordinates").strip("() ").removesuffix("...").split()))
    # The property dump truncates the list and rounds the first three vertices.
    expected = tuple(v for point in poly["points"][:3] for v in point)
    if len(coords) != len(expected) or not all(
            math.isclose(a, b, rel_tol=1e-5, abs_tol=1e-5) for a, b in zip(coords, expected)):
        raise ValueError("coordinate prefix differs")
    dynamic = compare_polylines(args.reader, args.dwgread, args.dir / "2018/Dynblocks.dwg", 605)
    counts = (sum(any(p.get("bulges") or []) for p in dynamic),
              sum(bool(p.get("vertexids")) for p in dynamic),
              sum(bool(p["flag"] & 512) for p in dynamic),
              sum(len(p["points"]) for p in dynamic))
    if counts != (173, 6, 306, 3716):
        raise ValueError(f"unexpected dynamic polyline coverage: {counts}")
    print("AC1032: 606 LWPOLYLINE records match LibreDWG; property dump also matches")


if __name__ == "__main__":
    main()
