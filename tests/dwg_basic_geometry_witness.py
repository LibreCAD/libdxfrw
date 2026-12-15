#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned ACadSharp basic geometry with DXF and optional LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess

from acadsharp_witness import SHA256

KINDS = {"LINE": "L", "POINT": "P", "CIRCLE": "C", "ARC": "A", "ELLIPSE": "E", "RAY": "R", "XLINE": "X", "SOLID": "S", "3DFACE": "F"}
COUNTS = {"L": 98, "P": 40, "C": 13, "A": 3, "E": 1, "R": 1, "X": 1, "S": 14, "F": 1}


def dxf_records(path):
    section = None
    record = []

    def consume(row):
        nonlocal section
        if not row:
            return None
        name = row[0][1]
        if name == "SECTION":
            section = next((v for c, v in row[1:] if c == 2), None)
        elif name == "ENDSEC":
            section = None
        elif section in ("BLOCKS", "ENTITIES") and name in KINDS:
            return name, dict(reversed(row[1:]))
        return None

    with path.open(encoding="utf-8", errors="replace") as stream:
        while True:
            code, value = stream.readline(), stream.readline()
            if not code and not value:
                break
            if not code or not value:
                raise ValueError("unpaired DXF group")
            code, value = int(code.strip()), value.strip()
            if code == 0:
                item = consume(record)
                if item:
                    yield item
                record = []
            record.append((code, value))
    item = consume(record)
    if item:
        yield item


def dxf_geometry(path):
    result = {k: [] for k in COUNTS}
    for name, tags in dxf_records(path):
        def number(code, default=0.0):
            return float(tags.get(code, default))

        def coord(base):
            return tuple(number(base + offset) for offset in (0, 10, 20))

        p = coord(10)
        thickness = number(39)
        normal = (number(210), number(220), number(230, 1.0))
        if name == "ELLIPSE":
            fields = (*p, *coord(11), *normal, number(40), number(41), number(42))
        elif name in ("RAY", "XLINE"):
            fields = (*p, *coord(11))
        elif name == "SOLID":
            fields = (*p, *coord(11), *coord(12), *coord(13), thickness, *normal)
        elif name == "3DFACE":
            fields = (*p, *coord(11), *coord(12), *coord(13), number(70))
        elif name == "LINE":
            fields = (*p, *coord(11), thickness, *normal)
        elif name == "POINT":
            fields = (*p, thickness, *normal, math.radians(number(50)))
        else:
            fields = (*p, number(40), thickness, *normal)
            if name == "ARC":
                fields += (math.radians(number(50)), math.radians(number(51)))
        result[KINDS[name]].append(fields)
    return result


def native_geometry(reader, path):
    output = subprocess.check_output([reader, str(path)], text=True)
    result = {k: [] for k in COUNTS}
    for line in output.splitlines():
        kind, *values = line.split()
        if kind in ("T", "M", "W"):
            continue
        result[kind].append(tuple(map(float, values)))
    return result


def libredwg_geometry(reader, path):
    output = subprocess.run([reader, "-O", "JSON", str(path)], check=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    result = {k: [] for k in COUNTS}
    for obj in json.loads(output.stdout)["OBJECTS"]:
        name = obj.get("entity")
        if name not in KINDS:
            continue
        normal = obj.get("extrusion", (0.0, 0.0, 1.0))
        thickness = obj.get("thickness", 0.0)
        if name == "ELLIPSE":
            fields = (*obj["center"], *obj["sm_axis"], *normal, obj["axis_ratio"], obj["start_angle"], obj["end_angle"])
        elif name in ("RAY", "XLINE"):
            fields = (*obj["point"], *obj["vector"])
        elif name == "SOLID":
            z = obj.get("elevation", 0.0)
            fields = (*[v for i in range(1, 5) for v in (*obj[f"corner{i}"], z)], thickness, *normal)
        elif name == "3DFACE":
            fields = (*[v for i in range(1, 5) for v in obj[f"corner{i}"]], obj.get("invis_flags", 0))
        elif name == "LINE":
            fields = (*obj["start"], *obj["end"], thickness, *normal)
        elif name == "POINT":
            fields = (obj["x"], obj["y"], obj["z"], thickness, *normal, obj["x_ang"])
        else:
            fields = (*obj["center"], obj["radius"], thickness, *normal)
            if name == "ARC":
                fields += (obj["start_angle"], obj["end_angle"])
        result[KINDS[name]].append(fields)
    return result


def compare(actual, reference, label, counts=COUNTS):
    for kind, count in counts.items():
        if len(actual[kind]) != count or len(reference[kind]) != count:
            raise ValueError(f"{label} {kind}: expected {count}, got "
                             f"{len(actual[kind])}/{len(reference[kind])}")
        remaining = reference[kind].copy()
        for row in actual[kind]:
            index = next((i for i, other in enumerate(remaining)
                          if len(row) == len(other) and all(
                              math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)
                              for a, b in zip(row, other))), None)
            if index is None:
                raise ValueError(f"{label} {kind}: unmatched geometry {row}")
            remaining.pop(index)


def equal_fields(actual, expected):
    return len(actual) == len(expected) and all(
        math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9) for a, b in zip(actual, expected))


def compare_polylines(reader, dwgread, path, count):
    lines = subprocess.check_output([reader, str(path)], text=True, timeout=90).splitlines()
    actual = [tuple(map(float, line.split()[1:])) for line in lines if line.startswith("W ")]
    objects = json.loads(subprocess.check_output(
        [dwgread, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=90))["OBJECTS"]
    reference = [obj for obj in objects if obj.get("entity") == "LWPOLYLINE"]
    expected = []
    for obj in reference:
        points = obj["points"]
        bulges = obj.get("bulges") or []
        ids = obj.get("vertexids") or []
        widths = obj.get("widths") or []
        if any(len(values) > len(points) for values in (bulges, ids, widths)):
            raise ValueError(f"{path}: unreviewed vertex attributes")
        # DWG flag bits 512/256 correspond to DXF closed/linetype generation.
        flags = int(bool(obj["flag"] & 512)) | (128 if obj["flag"] & 256 else 0)
        row = [flags, obj.get("elevation", 0), obj.get("thickness", 0),
               obj.get("const_width", 0), *obj.get("extrusion", (0, 0, 1)),
               len(points), len(points)]
        for i, (x, y) in enumerate(points):
            width = widths[i] if i < len(widths) else {}
            row.extend((x, y, width.get("start", 0), width.get("end", 0),
                        bulges[i] if i < len(bulges) else 0,
                        ids[i] if i < len(ids) else 0))
        expected.append(tuple(row))
    # Reader callback order follows block traversal; retain each vertex order.
    compare({"W": actual}, {"W": expected}, path, {"W": count})
    return reference


def compare_polyline(reader, dwgread, path):
    return compare_polylines(reader, dwgread, path, 1)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwg", required=True, type=Path)
    parser.add_argument("--dxf", required=True, type=Path)
    parser.add_argument("--version", required=True, choices=SHA256)
    parser.add_argument("--dwgread")
    args = parser.parse_args()
    for path, digest in zip((args.dwg, args.dxf), SHA256[args.version]):
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise SystemExit(f"{path}: witness SHA-256 mismatch")
    actual = native_geometry(args.reader, args.dwg)
    compare(actual, dxf_geometry(args.dxf), "DXF")
    if args.dwgread:
        compare(actual, libredwg_geometry(args.dwgread, args.dwg), "LibreDWG")
    print(f"{args.version}: 172 basic geometry records match"
          + (" DXF and LibreDWG" if args.dwgread else " DXF"))


if __name__ == "__main__":
    main()
