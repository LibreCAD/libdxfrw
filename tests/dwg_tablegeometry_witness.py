#!/usr/bin/env python3
"""Compare a pinned ACadSharp DWG's typed geometry with its ASCII DXF."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile

from acadsharp_witness import SHA256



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


def native_geometry(reader, path, dxf=False):
    mode = "--dump-dxf-witness" if dxf else "--dump-witness"
    output = subprocess.check_output([reader, mode, str(path)], text=True)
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


def libredwg_geometry(executable, path, allow_refs=False):
    run = subprocess.run([executable, "-O", "JSON", str(path)], check=True,
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    objects = json.loads(run.stdout)["OBJECTS"]
    result = {}
    for obj in objects:
        if obj.get("object") != "TABLEGEOMETRY":
            continue
        key = obj["numrows"], obj["numcols"]
        if key in result:
            raise ValueError("duplicate LibreDWG geometry dimensions")
        cells = []
        for cell in obj["cells"]:
            ref = cell["tablegeometry"]
            if (len(ref) != 4 or ref[0] != 4 or ref[2] != ref[3]
                    or (not allow_refs and ref != [4, 0, 0, 0])):
                raise ValueError("unexpected LibreDWG cell reference")
            contents = []
            for value in cell.get("geometry", []):
                contents.append(value["dist_top_left"] + value["dist_center"] + [
                    value["content_width"], value["content_height"], value["width"],
                    value["height"], value["flags"]])
            cells.append((cell["geom_data_flag"], cell["width_w_gap"],
                          cell["height_w_gap"], ref[2], len(contents), contents))
        result[key] = (len(cells), cells)
    return result


def compare_source_links(reader, dwgread, path):
    """Check the witnessed table dictionary, XRECORD and geometry edges."""
    run = subprocess.run([dwgread, "-O", "JSON", str(path)], check=True,
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    objects = json.loads(run.stdout)["OBJECTS"]
    by_handle = {obj["handle"][2]: obj for obj in objects
                 if isinstance(obj.get("handle"), list) and len(obj["handle"]) >= 3}
    output = subprocess.check_output([reader, "--dump-links", str(path)], text=True)
    native = set()
    for line in output.splitlines():
        parts = line.split()
        if parts:
            native.add((parts[0], *map(int, parts[1:])))
    checked = 0
    for geometry in objects:
        if geometry.get("object") != "TABLEGEOMETRY":
            continue
        handle = geometry["handle"][2]
        owner = geometry["ownerhandle"][-1]
        record = by_handle[owner]
        dictionary_handle = record["ownerhandle"][-1]
        dictionary = by_handle[dictionary_handle]
        table_handle = dictionary["ownerhandle"][-1]
        table = by_handle[table_handle]
        entry = dictionary["items"]["ACAD_XREC_ROUNDTRIP"]
        edges = {(code, value) for code, value in record["xdata"]
                 if code in (360, 361)}
        if (record.get("object") != "XRECORD"
                or dictionary.get("object") != "DICTIONARY"
                or table.get("entity") != "TABLE"
                or table["xdicobjhandle"][0] != 3
                or table["xdicobjhandle"][-1] != dictionary_handle
                or entry[2] != owner or entry[3] != owner
                or (361, handle) not in edges
                or not any(code == 360 and target in by_handle
                           and by_handle[target].get("ownerhandle", [None])[-1] == owner
                           for code, target in edges)
                or ("T", table_handle, dictionary_handle) not in native
                or ("G", handle, owner) not in native
                or ("D", dictionary_handle, table_handle, owner) not in native
                or any(("X", owner, dictionary_handle, code, target) not in native
                       for code, target in edges)):
            raise ValueError("TABLEGEOMETRY source ownership links differ")
        checked += 1
    if checked != 2:
        raise ValueError("expected two TABLEGEOMETRY ownership chains")


def compare_native(native, other):
    if native.keys() != other.keys():
        raise ValueError("LibreDWG geometry identities differ")
    for key, (count, cells) in native.items():
        other_count, other_cells = other[key]
        if count != other_count:
            raise ValueError(f"LibreDWG cell count differs: {key}")
        for i, (a, b) in enumerate(zip(cells, other_cells)):
            if (a[0] != b[0] or a[3:5] != b[3:5]
                    or not all(close(x, y) for x, y in zip(a[1:3], b[1:3]))):
                raise ValueError(f"LibreDWG cell differs: {key} {i}")
            for j, (v, w) in enumerate(zip(a[5], b[5])):
                if len(v) != len(w) or not all(close(x, y) for x, y in zip(v, w)):
                    raise ValueError(f"LibreDWG content differs: {key} {i} {j}")


def close(a, b):
    return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)


def isolated_dxf_geometry(reader, path, version):
    # The full producer DXF contains unrelated records outside this reader's
    # supported profile. Preserve the TABLEGEOMETRY groups in a minimal file.
    tags = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, version),
            (0, "ENDSEC"), (0, "SECTION"), (2, "OBJECTS")]
    for record in records(path):
        tags.extend(record)
    tags.extend([(0, "ENDSEC"), (0, "EOF")])
    with tempfile.TemporaryDirectory() as directory:
        isolated = Path(directory) / "geometry.dxf"
        isolated.write_text("".join(f"{code}\n{value}\n" for code, value in tags))
        return native_geometry(reader, isolated, dxf=True)


def generated_writer(reader, writer, dwgread):
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([writer, "--tablegeometry-writer", directory], check=True)
        for version in (15, 16, 17, 18):
            path = Path(directory) / f"libdxfrw-tablegeometry-{version}.dwg"
            native = native_geometry(reader, path)
            independent = libredwg_geometry(dwgread, path, allow_refs=True)
            compare_native(native, independent)
            expected = []
            for i in range(2):
                content = [1.0 + i, 2.0, 3.0, 4.0, 5.0 + i, 6.0,
                           7.0, 8.0, 9.0, 10.0, 17 + i]
                expected.append((i + 1, 2.5 + i, 3.5 + i,
                                 0 if i == 0 else 0x701, 1, [content]))
            compare_native({(1, 2): (2, expected)}, native)
    print("TABLEGEOMETRY writer: four versions match LibreDWG")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwg", type=Path)
    parser.add_argument("--dxf", type=Path)
    parser.add_argument("--dwgread", help="Optional independent LibreDWG dwgread executable")
    parser.add_argument("--version", choices=SHA256, default="AC1021")
    parser.add_argument("--writer", help="Generated file writer executable")
    args = parser.parse_args()
    if args.writer:
        if not args.dwgread:
            parser.error("--writer requires --dwgread")
        generated_writer(args.reader, args.writer, args.dwgread)
        return
    if not args.dwg or not args.dxf:
        parser.error("--dwg and --dxf are required for source witnesses")
    for kind, digest in zip(("dwg", "dxf"), SHA256[args.version]):
        if hashlib.sha256(getattr(args, kind).read_bytes()).hexdigest() != digest:
            raise SystemExit(f"{kind} witness SHA-256 mismatch")
    native = native_geometry(args.reader, args.dwg)
    compare_native(native, isolated_dxf_geometry(args.reader, args.dxf, args.version))
    if args.dwgread:
        compare_native(native, libredwg_geometry(args.dwgread, args.dwg))
        compare_source_links(args.reader, args.dwgread, args.dwg)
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
