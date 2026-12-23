#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare public dimension callbacks with LibreDWG on pinned ACadSharp drawings."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess


REVISION = "ba961f0b85957d6519b3d192a8b7dbf1655b2c74"
SAMPLES = {
    "AC1014": "d1ec4519be14ac49ecab5ec024ad951271e00261a1851f623a784a97ba6ede73",
    "AC1015": "8ffbdc713f5838cbbb1596a8422e2b607e5c9e79921e852cbb5abee4af76ea4e",
    "AC1018": "7d26f908516ec5fb89cc8054af33aff233b68a7b63208bbc5b7f9f4d9bff9866",
    "AC1021": "70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a",
    "AC1024": "53ecc28e54ff0bbfb022989c47fd1cb16eb07a98825309b66cdf316d900fe4ce",
    "AC1027": "4c63508dd794d5cdfb56c60aded47928999b02619ea8c2ef435a4b74e60d24d6",
    "AC1032": "0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528",
}
KINDS = {
    "linear": ("DIMENSION_LINEAR", 3, {"first": "xline1_pt", "second": "xline2_pt"}),
    "aligned": ("DIMENSION_ALIGNED", 2, {"first": "xline1_pt", "second": "xline2_pt"}),
    "radial": ("DIMENSION_RADIUS", 1, {"chord": "first_arc_pt", "leader": "leader_len"}),
    "diametric": ("DIMENSION_DIAMETER", 1, {"chord": "first_arc_pt", "leader": "leader_len"}),
    "angular": ("DIMENSION_ANG2LN", 1, {"first": "xline1start_pt", "second": "xline1end_pt",
        "third": "xline2start_pt", "arc": "xline2end_pt"}),
    "angular3p": ("DIMENSION_ANG3PT", 1, {"first": "xline1_pt", "second": "xline2_pt",
        "third": "center_pt"}),
    "ordinate": ("DIMENSION_ORDINATE", 2, {"first": "feature_location_pt",
        "second": "leader_endpt", "x_axis": "flag2"}),
}


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, timeout=120).stdout.decode("utf-8", "replace")


def equivalent(actual, expected):
    if isinstance(actual, list) and isinstance(expected, list):
        return len(actual) == len(expected) and all(equivalent(a, b) for a, b in zip(actual, expected))
    if isinstance(actual, (int, float)) and isinstance(expected, (int, float)):
        return math.isclose(actual, expected, rel_tol=1e-11, abs_tol=1e-10)
    return actual == expected


def model_members(objects, version):
    by_handle = {o["handle"][-1]: o for o in objects if "handle" in o}
    if len(by_handle) != sum("handle" in o for o in objects):
        raise AssertionError((version, "duplicate object handles"))
    model, = [o for o in objects if o.get("object") == "BLOCK_HEADER"
              and o.get("name", "").upper() == "*MODEL_SPACE"]
    if version <= "AC1015":
        current, last = model["first_entity"][-1], model["last_entity"][-1]
        members = set()
        while current not in members and current in by_handle:
            members.add(current)
            if current == last:
                return members, by_handle
            entity = by_handle[current]
            current = current + 1 if entity.get("nolinks") else entity["next_entity"][-1]
        raise AssertionError((version, "broken model-space chain", current, last))
    handles = [ref[-1] for ref in model["entities"]]
    if len(handles) != len(set(handles)) or not all(h in by_handle for h in handles):
        raise AssertionError((version, "invalid model-space membership"))
    return set(handles), by_handle


def inspect(path, version, codec, reader):
    objects = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    members, by_handle = model_members(objects, version)
    styles = {o["handle"][-1]: o["name"] for o in objects if o.get("object") == "DIMSTYLE"}
    dimension_blocks = set()
    for kind, (entity_type, count, fields) in KINDS.items():
        records = [o for o in objects if o.get("entity") == entity_type]
        if len(records) != count or any(o.get("extrusion") != [0, 0, 1] for o in records):
            raise AssertionError((path, kind, "unexpected source profile"))
        rows = [json.loads(line) for line in run(codec, "--inspect", kind, str(path)).splitlines()]
        callbacks = {row["handle"]: row for row in rows}
        handles = {o["handle"][-1] for o in records}
        if len(handles) != count or len(callbacks) != len(rows) or callbacks.keys() != handles:
            raise AssertionError((path, kind, "callback identities", handles, callbacks.keys()))
        for record in records:
            handle = record["handle"][-1]
            block_handle = record["block"][-1]
            block = by_handle.get(block_handle, {})
            layer = by_handle.get(record["layer"][-1], {})
            if (record.get("entmode") != 2 or handle not in members
                    or block_handle in dimension_blocks or block.get("object") != "BLOCK_HEADER"
                    or not block.get("name", "").upper().startswith("*D")
                    or layer.get("object") != "LAYER"):
                raise AssertionError((path, kind, handle, "dimension graph"))
            dimension_blocks.add(block_handle)
            style_ref, block_ref, layer_ref = record["dimstyle"], record["block"], record["layer"]
            expected = {"def": record["def_pt"], "mid": record["text_midpt"] + [record["elevation"]],
                        "style": styles[style_ref[-1]], "text": record.get("user_text", ""),
                        "owner": 0, "layer": layer_ref[-1], "layer_role": layer_ref[0],
                        "layer_name": layer["name"], "style_handle": style_ref[-1],
                        "style_role": style_ref[0], "block_handle": block_ref[-1],
                        "block_role": block_ref[0]}
            expected.update({key: record[field] for key, field in fields.items()})
            for key, value in expected.items():
                if not equivalent(callbacks[handle].get(key), value):
                    raise AssertionError((path, kind, handle, key, callbacks[handle].get(key), value))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus", type=Path, required=True,
                        help=f"ACadSharp samples directory at {REVISION}")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    for version, digest in SAMPLES.items():
        path = args.corpus / f"sample_{version}.dwg"
        data = path.read_bytes()
        if data[:6] != version.encode() or hashlib.sha256(data).hexdigest() != digest:
            raise AssertionError((path, "source identity"))
        inspect(path, version, args.codec, args.dwgread)
    print(f"{len(SAMPLES)} pinned ACadSharp drawings, {sum(k[1] for k in KINDS.values()) * len(SAMPLES)} dimensions matched")


if __name__ == "__main__":
    main()
