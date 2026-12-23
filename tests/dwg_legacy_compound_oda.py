#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check planned AC1015 compound ownership before and after an unaudited ODA resave."""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile


# The input programs deliberately use nonconsecutive and out-of-order handles.
MODEL = [0x130, 0x451, 0x999]
VERTICES = [0xA10, 0xA02, 0xA20]
CASES = {
    "polyline2d": (MODEL, [(0x451, "POLYLINE_2D", VERTICES, 0xA50)]),
    "polyline3d": (MODEL, [(0x451, "POLYLINE_3D", VERTICES, 0xA50)]),
    "polyline-multiple": ([0x451, 0x777], [
        (0x451, "POLYLINE_2D", VERTICES[:2], 0xA50),
        (0x777, "POLYLINE_3D", [0xC11, 0xC00], 0xC50)]),
    "two-inserts": (MODEL + [0x777, 0xB00], [
        (0x451, "INSERT", [0xA10, 0xA02], 0xA50),
        (0x777, "INSERT", [0xC10], 0xC50)]),
}


def check(reader, path, legacy):
    if path.with_suffix(".dwg.err").exists():
        raise ValueError(f"ODA rejected {path.name}")
    with path.open("rb") as stream:
        if stream.read(6) != (b"AC1015" if legacy else b"AC1032"):
            raise ValueError(f"unexpected version in {path}")
    data = subprocess.run([reader, "-O", "JSON", str(path)], check=True,
                          capture_output=True, timeout=30)
    objects = json.loads(data.stdout)["OBJECTS"]
    blocks = [o for o in objects if o.get("object") == "BLOCK_HEADER"]
    block, = [o for o in blocks if o["name"] == "*Model_Space"]
    if not legacy and any(o.get("entities") for o in blocks if o is not block):
        raise ValueError(f"entities leaked into an empty block in {path}")
    entities = [o for o in objects if "entity" in o and o["entity"] not in ("BLOCK", "ENDBLK")]
    by_handle = {o["handle"][-1]: o for o in entities}
    model, compounds = CASES[path.stem]

    def chain(owner, field, order):
        if legacy:
            if (owner["first_" + field][-1], owner["last_" + field][-1]) != (order[0], order[-1]):
                raise ValueError(f"wrong {field} endpoints in {path}")
            for previous, handle, following in zip([0] + order, order, order[1:] + [0]):
                item = by_handle[handle]
                if (item["prev_entity"][-1], item["next_entity"][-1]) != (previous, following):
                    raise ValueError(f"wrong neighbors at {handle:X} in {path}")
        elif [h[-1] for h in owner[field]] != order:
            raise ValueError(f"wrong {field} membership in {path}")

    chain(block, "entity" if legacy else "entities", model)
    expected = set(model)
    for handle, kind, children, end in compounds:
        parent = by_handle[handle]
        child_kind = kind.replace("POLYLINE", "VERTEX") if kind != "INSERT" else "ATTRIB"
        field = "vertex" if kind != "INSERT" else ("attrib" if legacy else "attribs")
        chain(parent, field, children)
        if parent["entity"] != kind or parent["seqend"][-1] != end:
            raise ValueError(f"wrong parent or SEQEND at {handle:X} in {path}")
        if legacy and any(by_handle[end][key][-1] for key in ("prev_entity", "next_entity")):
            raise ValueError(f"SEQEND {end:X} embedded in a chain in {path}")
        for child in children + [end]:
            item = by_handle[child]
            if (item["entity"] != ("SEQEND" if child == end else child_kind)
                    or item["ownerhandle"][-1] != handle):
                raise ValueError(f"wrong child at {child:X} in {path}")
            if kind in ("POLYLINE_2D", "POLYLINE_3D") and child != end:
                index = children.index(child)
                expected_point = [index, index * 2, 0 if kind == "POLYLINE_2D" else index + 1]
                if item["point"] != expected_point:
                    raise ValueError(f"wrong vertex point at {child:X} in {path}")
            expected.add(child)
    if set(by_handle) != expected or len(entities) != len(expected):
        raise ValueError(f"extra, missing or duplicate entity in {path}")


def check_text_fields(reader, path, legacy):
    """Compare shared TEXT/ATTRIB fields across the native format conversion."""
    with path.open("rb") as stream:
        if stream.read(6) != (b"AC1015" if legacy else b"AC1032"):
            raise ValueError(f"unexpected version in {path}")
    result = subprocess.run([reader, "-O", "JSON", str(path)], check=True,
                            capture_output=True, timeout=30)
    objects = json.loads(result.stdout)["OBJECTS"]
    styles = {o["handle"][-1]: o["name"] for o in objects if o.get("object") == "STYLE"}
    by_handle = {o["handle"][-1]: o for o in objects if "entity" in o}
    if path.stem == "chain-text":
        expected = {
            0x451: ("TEXT", "single", "CHAIN_STYLE", [1, 2], 2.5),
            0x130: ("MTEXT", r"first\Psecond", "CHAIN_STYLE", [4, 5, 0], 3.0),
        }
    else:
        expected = {
            0xA10: ("ATTRIB", "ONE", "ISO3098", [3, 4], 0.5),
            0xA02: ("ATTRIB", "TWO", "ISO3098", [4, 5], 0.75),
            0xC10: ("ATTRIB", "THREE", "ISO3098", [9, 10], 0.6),
        }
    for handle, (kind, value, style, point, height) in expected.items():
        item = by_handle[handle]
        actual_point = item["ins_pt"]
        if (item["entity"] != kind or item.get("text_value", item.get("text")) != value
                or styles[item["style"][-1]] != style or actual_point[:len(point)] != point
                or not math.isclose(item.get("height", item.get("text_height")), height)):
            raise ValueError(f"wrong text fields at {handle:X} in {path}")
        if kind == "ATTRIB":
            tag, degrees, owner = {0xA10: ("FIRST", 15, 0x451),
                                   0xA02: ("SECOND", 25, 0x451),
                                   0xC10: ("SINGLE", 0, 0x777)}[handle]
            if (item["tag"] != tag or item["ownerhandle"][-1] != owner
                    or not math.isclose(item.get("rotation", 0), math.radians(degrees), abs_tol=1e-12)):
                raise ValueError(f"wrong attribute fields at {handle:X} in {path}")


def main():
    parser = argparse.ArgumentParser()
    for name in ("polyline", "insert", "text", "dwgread", "oda"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="legacy-compound-") as root:
        source, target = Path(root) / "in", Path(root) / "out"
        source.mkdir()
        target.mkdir()
        for writer in (args.polyline, args.insert, args.text):
            subprocess.run([writer, "--keep"], check=True, timeout=60,
                           env=dict(os.environ, TMPDIR=root, TEMP=root, TMP=root))
        for name in CASES:
            fixture, = Path(root).glob(f"libdxfrw-legacy-*/{name}.dwg")
            path = source / fixture.name
            fixture.rename(path)
            check(args.dwgread, path, True)
        for name in ("named-style-inserts", "chain-text"):
            fixture, = Path(root).glob(f"libdxfrw-legacy-*/{name}.dwg")
            path = source / (name + ".dwg")
            fixture.rename(path)
            check_text_fields(args.dwgread, path, True)
        subprocess.run([args.oda, str(source), str(target), "ACAD2018", "DWG", "0", "0", "*.dwg"],
                       check=True, capture_output=True, timeout=120)
        for name in CASES:
            check(args.dwgread, target / (name + ".dwg"), False)
        for name in ("named-style-inserts", "chain-text"):
            check_text_fields(args.dwgread, target / (name + ".dwg"), False)


if __name__ == "__main__":
    main()
