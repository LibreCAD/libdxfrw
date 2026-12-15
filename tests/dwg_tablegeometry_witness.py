#!/usr/bin/env python3
"""Compare a pinned ACadSharp DWG's typed geometry with its ASCII DXF."""
import argparse
import hashlib
import math
from pathlib import Path
import subprocess

SHA256 = {
    "dwg": "70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a",
    "dxf": "39ebdd9a48fef7a6240a04e3b5ca6d45ba5bb30b560fb9dadf26774e1af83731",
}


def records(path):
    lines = path.read_text(errors="replace").splitlines()
    if len(lines) % 2:
        raise ValueError("unpaired DXF group")
    result = []
    for i in range(0, len(lines), 2):
        code, value = int(lines[i].strip()), lines[i + 1].strip()
        if code == 0:
            result.append([])
        if result:
            result[-1].append((code, value))
    return [r for r in result if r[0] == (0, "TABLEGEOMETRY")]


def dxf_geometry(record):
    # The owner and object handles can differ between independently saved files.
    items = iter(record[1:])

    def take(code, convert=float):
        actual, value = next(items)
        if actual != code:
            raise ValueError(f"expected DXF group {code}, got {actual}")
        return convert(value)

    take(5, str)
    take(330, str)
    if take(100, str) != "AcDbTableGeometry":
        raise ValueError("wrong subclass")
    rows, cols, count = (take(c, int) for c in (90, 91, 92))
    cells = []
    for _ in range(count):
        flags = take(93, int)
        width, height = take(40), take(41)
        ref = int(take(330, str), 16)
        contents = []
        for _ in range(take(94, int)):
            contents.append([take(c) for c in (10, 20, 30, 11, 21, 31, 43, 44, 45, 46, 95)])
        cells.append((flags, width, height, ref, contents))
    if next(items, None) is not None:
        raise ValueError("unexpected trailing DXF groups")
    return rows, cols, cells


def dwg_geometry(reader, path):
    output = subprocess.check_output([reader, "--dump-witness", str(path)], text=True)
    result = {}
    current = cell = None
    for line in output.splitlines():
        kind, *values = line.split()
        if kind == "G":
            rows, cols, count = map(int, values)
            current = []
            if (rows, cols) in result:
                raise ValueError("duplicate geometry dimensions")
            result[rows, cols] = (count, current)
        elif kind == "C" and current is not None:
            flags, width, height, ref, count = values
            cell = []
            current.append((int(flags), float(width), float(height), int(ref), int(count), cell))
        elif kind == "V" and cell is not None:
            cell.append(list(map(float, values)))
        else:
            raise ValueError("unexpected native output")
    for count, cells in result.values():
        if count != len(cells) or any(c[4] != len(c[5]) for c in cells):
            raise ValueError("incomplete native geometry")
    return result


def close(a, b):
    return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwg", required=True, type=Path)
    parser.add_argument("--dxf", required=True, type=Path)
    args = parser.parse_args()
    for kind in ("dwg", "dxf"):
        if hashlib.sha256(getattr(args, kind).read_bytes()).hexdigest() != SHA256[kind]:
            raise SystemExit(f"{kind} witness SHA-256 mismatch")
    native = dwg_geometry(args.reader, args.dwg)
    expected = [dxf_geometry(r) for r in records(args.dxf)]
    if len(expected) != 2 or len(native) != 2:
        raise SystemExit("expected two geometry records")
    checked = 0
    for rows, cols, cells in expected:
        count, actual = native.pop((rows, cols))
        if count != len(cells):
            raise SystemExit("cell count mismatch")
        for i, (a, b) in enumerate(zip(actual, cells)):
            flags, width, height, ref, n, contents = a
            ef, ew, eh, er, ec = b
            if flags != ef or not close(width, ew) or not close(height, eh) or ref != er or n != len(ec):
                raise SystemExit(f"cell mismatch: {rows}x{cols} cell {i}")
            for j, (v, ev) in enumerate(zip(contents, ec)):
                if len(v) != len(ev) or not all(close(x, y) for x, y in zip(v, ev)):
                    raise SystemExit(f"content mismatch: {rows}x{cols} cell {i} content {j}")
            checked += 1
    print(f"TABLEGEOMETRY witness: 2 records, {checked} cells match")


if __name__ == "__main__":
    main()
