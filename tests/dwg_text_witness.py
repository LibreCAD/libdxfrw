#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned TEXT and MTEXT fields with independent DXF and DWG decodes."""
import argparse
from collections import defaultdict
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess

from acadsharp_witness import SHA256
from dwg_basic_geometry_witness import verify_entity_graph

COUNTS = {"T": 29, "M": 36}


def normalize(text):
    # DXF caret newline, MTEXT paragraph and Unicode escape representations.
    text = re.sub(r"\\U\+([0-9a-fA-F]{4})",
                  lambda match: chr(int(match[1], 16)), text)
    return text.replace("^J", "\n").replace("\\P", "\n")


def native(reader, path):
    result = defaultdict(list)
    for line in subprocess.check_output([reader, str(path)], text=True).splitlines():
        kind, *values = line.split()
        if kind in COUNTS:
            text = "" if values[-1] == "-" else bytes.fromhex(values[-1]).decode("utf-8")
            result[kind].append((tuple(map(float, values[:-1])), text))
    return result


def dxf_records(path):
    section, record = None, []

    def consume(row):
        nonlocal section
        if not row:
            return
        name = row[0][1]
        if name == "SECTION":
            section = next((value for code, value in row if code == 2), None)
        elif name == "ENDSEC":
            section = None
        elif section in ("BLOCKS", "ENTITIES") and name in ("TEXT", "MTEXT"):
            yield name, row[1:]

    with path.open(encoding="utf-8", errors="strict") as stream:
        while True:
            code, value = stream.readline(), stream.readline()
            if not code and not value:
                break
            if not code or not value:
                raise ValueError("unpaired DXF group")
            code, value = int(code.strip()), value.rstrip("\r\n")
            if code == 0:
                yield from consume(record)
                record = []
            record.append((code, value))
    yield from consume(record)


def dxf(path):
    result = defaultdict(list)
    for kind, pairs in dxf_records(path):
        # R2018 may append a redundant embedded context with repeated codes.
        pairs = pairs[:next((i for i, (code, _) in enumerate(pairs)
                             if code == 101), len(pairs))]
        tags = dict(pairs)

        def number(code, default=0):
            return float(tags.get(code, default))

        def coord(code, default=(0, 0, 0)):
            return tuple(number(code + i * 10, default[i]) for i in range(3))

        point = coord(10)
        normal = coord(210, (0, 0, 1))
        if kind == "TEXT":
            fields = (*point, *coord(11, point), *normal, number(39), number(40),
                      number(41, 1), number(50), number(51), number(71),
                      number(72), number(73))
            result["T"].append((fields, tags.get(1, "")))
        else:
            fields = (*point, *normal, *coord(11, (1, 0, 0)), number(41),
                      number(46), number(40), number(71, 1), number(72, 1),
                      number(73, 1), number(44, 1), number(90))
            text = "".join(value for code, value in pairs if code in (1, 3))
            result["M"].append((fields, text))
    return result


def libredwg(reader, path):
    output = subprocess.check_output([reader, "-O", "JSON", str(path)], text=True)
    result = defaultdict(list)
    for obj in json.loads(output)["OBJECTS"]:
        kind = obj.get("entity")
        if kind == "TEXT":
            point = obj["ins_pt"]
            align = obj.get("alignment_pt", point)
            z = obj.get("elevation", 0)
            fields = (*point[:2], z, *align[:2], z, *obj["extrusion"],
                      obj.get("thickness", 0), obj["height"], obj.get("width_factor", 1),
                      math.degrees(obj.get("rotation", 0)),
                      math.degrees(obj.get("oblique_angle", 0)),
                      obj.get("generation", 0), obj.get("horiz_alignment", 0),
                      obj.get("vert_alignment", 0))
            result["T"].append((fields, obj["text_value"]))
        elif kind == "MTEXT":
            fields = (*obj["ins_pt"], *obj["extrusion"], *obj["x_axis_dir"],
                      obj["rect_width"], obj.get("rect_height", 0), obj["text_height"],
                      obj["attachment"], obj["flow_dir"], obj["linespace_style"],
                      obj["linespace_factor"], obj.get("bg_fill_flag", 0))
            result["M"].append((fields, obj["text"]))
    return result


def compare(actual, reference, label, counts=None):
    def matches(a, b):
        return (normalize(a[1]) == normalize(b[1]) and len(a[0]) == len(b[0])
                and all(math.isclose(x, y, rel_tol=1e-9, abs_tol=1e-9)
                        for x, y in zip(a[0], b[0])))

    for kind, count in (COUNTS if counts is None else counts).items():
        remaining = reference[kind].copy()
        if len(actual[kind]) != count or len(remaining) != count:
            raise ValueError(f"{label} {kind}: expected {count}, got "
                             f"{len(actual[kind])}/{len(remaining)}")
        for row in actual[kind]:
            index = next((i for i, other in enumerate(remaining) if matches(row, other)), None)
            if index is None:
                raise ValueError(f"{label} {kind}: unmatched text or fields at {row[0][:3]}")
            remaining.pop(index)


def text_graph(reader, dwgread, path):
    output = subprocess.run([reader, "--text-graph", str(path)], check=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            text=True, timeout=90).stdout
    rows, styles = {}, {}

    def decode_name(value):
        return "" if value == "-" else bytes.fromhex(value).decode("utf-8")

    for line in output.splitlines():
        kind, handle, owner, layer, role, name, style, style_role, style_name = line.split()
        handle = int(handle)
        if handle in rows:
            raise AssertionError((path, "duplicate text callback", handle))
        rows[handle] = (kind, int(owner), int(layer), int(role), decode_name(name))
        styles[handle] = (int(style), int(style_role), decode_name(style_name))

    objects = json.loads(subprocess.run(
        [dwgread, "-O", "JSON", str(path)], check=True, stdout=subprocess.PIPE,
        stderr=subprocess.PIPE, timeout=90).stdout)["OBJECTS"]
    verify_entity_graph(rows, objects, path, {"TEXT": "T", "MTEXT": "M"}, COUNTS)
    by_handle = {obj["handle"][-1]: obj for obj in objects if "handle" in obj}
    verify_text_styles(styles, by_handle, path)

    # The style comparison must detect a changed reference or resolved name.
    handle = next(iter(styles))
    style, role, name = styles[handle]
    for changed in ((style + 1, role, name), (style, role ^ 1, name),
                    (style, role, name + "_changed")):
        altered = dict(styles)
        altered[handle] = changed
        try:
            verify_text_styles(altered, by_handle, path)
        except AssertionError:
            continue
        raise AssertionError((path, "text style mutation accepted", changed))


def verify_text_styles(styles, by_handle, path):
    for handle, (style, role, name) in styles.items():
        source = by_handle[handle]["style"]
        target = by_handle.get(style, {})
        if (style != source[-1] or role != source[0] or target.get("object") != "STYLE"
                or name != target.get("name")):
            raise AssertionError((path, handle, "text style link", styles[handle], source))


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
    actual = native(args.reader, args.dwg)
    compare(actual, dxf(args.dxf), "DXF")
    if args.dwgread:
        compare(actual, libredwg(args.dwgread, args.dwg), "LibreDWG")
        text_graph(args.reader, args.dwgread, args.dwg)
    print(f"{args.version}: 29 TEXT and 36 MTEXT match"
          + (" DXF and LibreDWG, including block, layer and style links" if args.dwgread else " DXF"))


if __name__ == "__main__":
    main()
