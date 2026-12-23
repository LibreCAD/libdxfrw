#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare public LWPOLYLINE callbacks with LibreDWG on pinned ACadSharp drawings."""
import argparse
import hashlib
import json
from pathlib import Path
from dwg_dimension_native_oracle import REVISION, SAMPLES, equivalent, run


def inspect(path, version, codec, reader):
    data = path.read_bytes()
    if data[:6] != version.encode() or hashlib.sha256(data).hexdigest() != SAMPLES[version]:
        raise AssertionError((path, "source identity"))
    objects = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    by_handle = {o["handle"][-1]: o for o in objects if "handle" in o}
    if len(by_handle) != sum("handle" in o for o in objects):
        raise AssertionError((path, "duplicate object handles"))
    membership = {}
    for block in (o for o in objects if o.get("object") == "BLOCK_HEADER"):
        block_id = block["handle"][-1]
        if "entities" in block:
            handles = [h[-1] for h in block["entities"]]
        elif block.get("first_entity") and block["first_entity"][-1]:
            current, last = block["first_entity"][-1], block["last_entity"][-1]
            handles, seen = [], set()
            while current in by_handle and current not in seen:
                seen.add(current)
                handles.append(current)
                if current == last:
                    break
                entity = by_handle[current]
                current = current + 1 if entity.get("nolinks") else entity["next_entity"][-1]
            if not handles or handles[-1] != last:
                raise AssertionError((path, block_id, "broken legacy chain"))
        else:
            handles = []
        for handle in handles:
            membership.setdefault(handle, []).append(block_id)
    records = {o["handle"][-1]: o for o in objects if o.get("entity") == "LWPOLYLINE"}
    rows = [json.loads(line) for line in run(codec, "--inspect-dwg", str(path)).splitlines()]
    callbacks = {row["handle"]: row for row in rows}
    if len(records) != 23 or len(callbacks) != len(rows) or callbacks.keys() != records.keys():
        raise AssertionError((path, "callback identities", records.keys(), callbacks.keys()))
    for handle, record in records.items():
        row = callbacks[handle]
        owners = membership.get(handle, [])
        layer = by_handle.get(record["layer"][-1], {})
        if len(owners) != 1 or layer.get("object") != "LAYER" or row["layer"].casefold() != layer["name"].casefold():
            raise AssertionError((path, handle, "block membership or layer"))
        block = by_handle[owners[0]]
        if record.get("entmode") == 0:
            if record["ownerhandle"][-1] != owners[0] or row["parent"] != owners[0]:
                raise AssertionError((path, handle, "explicit owner"))
        elif record.get("entmode") == 2:
            if block["name"].upper() != "*MODEL_SPACE" or row["parent"] != 0:
                raise AssertionError((path, handle, "model-space owner"))
        else:
            raise AssertionError((path, handle, "unexpected entity mode"))
        points, widths = record["points"], record.get("widths") or []
        bulges, ids = record.get("bulges") or [], record.get("vertexids") or []
        if any(len(values) > len(points) for values in (widths, bulges, ids)):
            raise AssertionError((path, handle, "vertex arrays"))
        vertices = []
        for j, (x, y) in enumerate(points):
            width = widths[j] if j < len(widths) else {}
            vertices.append([x, y, width.get("start", 0), width.get("end", 0),
                             bulges[j] if j < len(bulges) else 0,
                             ids[j] if j < len(ids) else 0])
        expected = {"flags": int(bool(record["flag"] & 512)) | (128 if record["flag"] & 256 else 0),
                    "elevation": record.get("elevation", 0), "thickness": record.get("thickness", 0),
                    "width": record.get("const_width", 0), "extrusion": record.get("extrusion", [0, 0, 1]),
                    "vertices": vertices}
        for field, value in expected.items():
            if not equivalent(row.get(field), value):
                raise AssertionError((path, handle, field, row.get(field), value))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus", type=Path, required=True,
                        help=f"ACadSharp samples directory at {REVISION}")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    for version in SAMPLES:
        inspect(args.corpus / f"sample_{version}.dwg", version, args.codec, args.dwgread)
    print(f"{len(SAMPLES)} pinned drawings, {23 * len(SAMPLES)} LWPOLYLINE records matched")


if __name__ == "__main__":
    main()
