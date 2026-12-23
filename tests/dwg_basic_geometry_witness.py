#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned ACadSharp basic geometry with DXF and optional LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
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


def geometry_graph(reader, dwgread, path, kinds=KINDS, counts=COUNTS, mode="--graph"):
    """Compare public callback identities with independent physical records."""
    output = subprocess.run([reader, mode, str(path)], check=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            text=True, timeout=90).stdout
    rows = {}
    for line in output.splitlines():
        kind, handle, owner, layer, role, name = line.split()
        handle = int(handle)
        if handle in rows:
            raise AssertionError((path, "duplicate callback", handle))
        rows[handle] = (kind, int(owner), int(layer), int(role),
                        bytes.fromhex(name).decode("utf-8") if name != "-" else "")
    objects = json.loads(subprocess.run(
        [dwgread, "-O", "JSON", str(path)], check=True, stdout=subprocess.PIPE,
        stderr=subprocess.PIPE, timeout=90).stdout)["OBJECTS"]
    verify_entity_graph(rows, objects, path, kinds, counts)
    # Check that the oracle rejects changes to a callback's link evidence.
    handle = next(iter(rows))
    kind, owner, layer, role, name = rows[handle]
    for changed in ((kind, owner + 1, layer, role, name),
                    (kind, owner, layer + 1, role, name),
                    (kind, owner, layer, role ^ 1, name),
                    (kind, owner, layer, role, name + "_changed")):
        altered = dict(rows)
        altered[handle] = changed
        try:
            verify_entity_graph(altered, objects, path, kinds, counts)
        except AssertionError:
            continue
        raise AssertionError((path, "graph mutation accepted", changed))

    # Removing a physical block membership must also invalidate the graph.
    block_index = next(i for i, obj in enumerate(objects)
                       if obj.get("object") == "BLOCK_HEADER"
                       and any(ref[-1] == handle for ref in obj.get("entities", [])))
    altered_objects = list(objects)
    block = dict(objects[block_index])
    block["entities"] = [ref for ref in block["entities"] if ref[-1] != handle]
    altered_objects[block_index] = block
    try:
        verify_entity_graph(rows, altered_objects, path, kinds, counts)
    except AssertionError:
        pass
    else:
        raise AssertionError((path, "missing block membership accepted", handle))


def verify_entity_graph(rows, objects, path, kinds=KINDS, expected_counts=COUNTS):
    by_handle = {o["handle"][-1]: o for o in objects if "handle" in o}
    if len(by_handle) != sum("handle" in o for o in objects):
        raise AssertionError((path, "duplicate source handles"))
    records = {h: o for h, o in by_handle.items() if o.get("entity") in kinds}
    if rows.keys() != records.keys():
        raise AssertionError((path, "callback identities", rows.keys(), records.keys()))
    counts = {kind: 0 for kind in expected_counts}
    memberships = {}
    for block in objects:
        if block.get("object") != "BLOCK_HEADER":
            continue
        for ref in block.get("entities", []):
            handle = ref[-1]
            if handle in records:
                memberships.setdefault(handle, []).append(block)
    for handle, record in records.items():
        kind, owner, layer, role, name = rows[handle]
        expected_kind = kinds[record["entity"]]
        counts[expected_kind] += 1
        layer_ref = record["layer"]
        target = by_handle.get(layer_ref[-1], {})
        blocks = memberships.get(handle, [])
        mode = record.get("entmode")
        if len(blocks) != 1 or target.get("object") != "LAYER":
            raise AssertionError((path, handle, "source graph"))
        block = blocks[0]
        if mode == 2:
            if block.get("name", "").upper() != "*MODEL_SPACE" or "ownerhandle" in record:
                raise AssertionError((path, handle, "implicit model space"))
            expected_owner = 0
        elif mode == 0:
            expected_owner = record["ownerhandle"][-1]
            if expected_owner != block["handle"][-1]:
                raise AssertionError((path, handle, "explicit block owner"))
        else:
            raise AssertionError((path, handle, "unreviewed entity mode", mode))
        if (kind != record["entity"] or owner != expected_owner
                or layer != layer_ref[-1] or role != layer_ref[0]
                or name != target.get("name")):
            raise AssertionError((path, handle, "callback graph", rows[handle],
                                  expected_owner, layer_ref, target.get("name")))
    if counts != expected_counts:
        raise AssertionError((path, "source profile counts", counts))


def dxf_block_names(path):
    names, inserts, attributes, record = {}, {}, {}, []

    def consume():
        if record and record[0] == (0, "ATTRIB"):
            tags = dict(record[1:])
            handle = int(tags[5], 16)
            embedded = next((i for i, pair in enumerate(record) if pair[0] == 101), None)
            text_tags = record[embedded + 1:] if embedded is not None else record[1:]
            attributes[handle] = (tags[2], "".join(v for c, v in text_tags if c in (1, 3)))
        if record and record[0] in ((0, "BLOCK_RECORD"), (0, "INSERT")):
            tags = dict(record[1:])
            handle = int(tags[5], 16)
            destination = names if record[0][1] == "BLOCK_RECORD" else inserts
            if handle in destination:
                raise AssertionError((path, "duplicate DXF record", handle))
            destination[handle] = tags[2]

    with path.open(encoding="utf-8", errors="strict") as stream:
        while True:
            code, value = stream.readline(), stream.readline()
            if not code and not value:
                break
            if not code or not value:
                raise ValueError("unpaired DXF group")
            code, value = int(code.strip()), value.rstrip("\r\n")
            if code == 0:
                consume()
                record = []
            record.append((code, value))
    consume()
    return names, inserts, attributes


def insert_graph(reader, dwgread, path, dxf):
    output = subprocess.run([reader, "--insert-graph", str(path)], check=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            text=True, timeout=90).stdout
    objects = json.loads(subprocess.run(
        [dwgread, "-O", "JSON", str(path)], check=True, stdout=subprocess.PIPE,
        stderr=subprocess.PIPE, timeout=90).stdout)["OBJECTS"]
    by_handle = {obj["handle"][-1]: obj for obj in objects if "handle" in obj}
    block_names, insert_names, dxf_attributes = dxf_block_names(dxf)
    inserts, attributes, targets = {}, {}, {}

    def name(value):
        return "" if value == "-" else bytes.fromhex(value).decode("utf-8")

    for line in output.splitlines():
        kind, handle, owner, layer, role, layer_name, *rest = line.split()
        handle = int(handle)
        common = (kind, int(owner), int(layer), int(role), name(layer_name))
        if kind == "INSERT":
            target, target_role, target_name, seq, seq_role, count, *refs = rest
            if handle in inserts or len(refs) != 2 * int(count):
                raise AssertionError((path, "insert callback structure", handle))
            inserts[handle] = common
            targets[handle] = (int(target), int(target_role), name(target_name),
                               int(seq), int(seq_role),
                               list(zip(map(int, refs[::2]), map(int, refs[1::2]))))
        elif kind == "ATTRIB":
            parent, style, style_role, style_name, tag, value, *embedded = rest
            if len(embedded) not in (0, 4):
                raise AssertionError((path, "attribute callback structure", handle))
            if handle in attributes:
                raise AssertionError((path, "duplicate attribute", handle))
            attributes[handle] = (common, int(parent), int(style), int(style_role),
                                  name(style_name), name(tag), name(value), embedded)
        else:
            raise AssertionError((path, "unexpected callback", kind))
    verify_entity_graph(inserts, objects, path, {"INSERT": "INSERT"}, {"INSERT": 14})
    expected_attributes, dxf_missing = set(), 0
    for handle, (target, role, target_name, seq, seq_role, refs) in targets.items():
        record = by_handle[handle]
        source_target = record["block_header"]
        block = by_handle.get(target, {})
        # LibreDWG truncates anonymous names such as *U25 to *U in this
        # corpus. The separately saved DXF supplies the INSERT name. Its
        # anonymous block record can have a different handle after saving.
        source_name = block.get("name")
        name_matches = (source_name == target_name or
                        (source_name == "*U" and re.fullmatch(r"\*U\d+", target_name)))
        if handle not in insert_names:
            dxf_missing += 1
            if source_name != target_name:
                raise AssertionError((path, handle, "missing DXF insert name"))
        if (target != source_target[-1] or role != source_target[0]
                or block.get("object") != "BLOCK_HEADER" or not name_matches
                or insert_names.get(handle, source_name) != target_name
                or target_name not in block_names.values()):
            raise AssertionError((path, handle, "insert block target"))
        source_refs = record.get("attribs", [])
        source_seq = record.get("seqend", [0, 0])
        if (refs != [(ref[-1], ref[0]) for ref in source_refs]
                or (seq, seq_role) != (source_seq[-1], source_seq[0])):
            raise AssertionError((path, handle, "insert compound references"))
        if seq and (by_handle.get(seq, {}).get("entity") != "SEQEND"
                    or by_handle[seq]["ownerhandle"][-1] != handle):
            raise AssertionError((path, handle, "sequence owner"))
        for child, _ in refs:
            expected_attributes.add(child)
            source = by_handle[child]
            common, parent, style, style_role, style_name, tag, value, embedded = attributes[child]
            layer_ref, style_ref = source["layer"], source["style"]
            layer, style_record = by_handle[layer_ref[-1]], by_handle[style_ref[-1]]
            if (source.get("entity") != "ATTRIB" or source["ownerhandle"][-1] != handle
                    or common != ("ATTRIB", handle, layer_ref[-1], layer_ref[0], layer["name"])
                    or parent != handle or style != style_ref[-1] or style_role != style_ref[0]
                    or style_record.get("object") != "STYLE" or style_name != style_record["name"]
                    or tag != source["tag"] or value != source["text_value"]):
                raise AssertionError((path, child, "attribute graph or values"))
            if embedded:
                nested_style, nested_role, nested_name, nested_text = embedded
                if (source.get("mtext_type") != 2 or int(nested_style) != style
                        or int(nested_role) != style_role or name(nested_name) != style_name
                        or dxf_attributes.get(child) != (tag, name(nested_text))):
                    raise AssertionError((path, child, "embedded attribute text"))
            elif source.get("mtext_type") == 2:
                raise AssertionError((path, child, "missing embedded attribute"))
    if set(attributes) != expected_attributes or len(attributes) != 4:
        raise AssertionError((path, "attribute callback inventory"))
    if dxf_missing != 2:
        raise AssertionError((path, "DXF insert handle coverage", dxf_missing))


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
        geometry_graph(args.reader, args.dwgread, args.dwg)
        geometry_graph(args.reader, args.dwgread, args.dwg,
                       {"LWPOLYLINE": "LWPOLYLINE"}, {"LWPOLYLINE": 23},
                       "--polyline-graph")
        insert_graph(args.reader, args.dwgread, args.dwg, args.dxf)
    print(f"{args.version}: 172 basic geometry records match"
          + (" DXF and LibreDWG, including block and layer links" if args.dwgread else " DXF"))


if __name__ == "__main__":
    main()
