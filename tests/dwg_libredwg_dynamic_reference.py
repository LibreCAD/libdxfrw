#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare bounded AC1032 linear parameter and grip fields with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess

SHA256 = "95cc558d02a2596d13ce2a8da30e22c734a5fba7e0ba990fcf203955674c7f88"
KINDS = {"BLOCKLINEARPARAMETER", "BLOCKLINEARGRIP"}
COMMON = {
    "kind": "object", "parent": "evalexpr.parentid", "major": "evalexpr.major",
    "minor": "evalexpr.minor", "value_code": "evalexpr.value_code",
    "node": "evalexpr.nodeid", "name": "name", "eed": "eed1071",
}
PARAMETER = {
    "show": "show_properties", "chain": "chain_actions", "first": "def_basept",
    "second": "def_endpt", "base": "parameter_base_location",
    "distance_name": "distance_name", "distance_desc": "distance_desc",
    "distance": "distance", "flags": "flags", "minimum": "minimum",
    "maximum": "maximum", "increment": "increment", "values": "valuelist",
    "states": "prop_states",
}
GRIP = {
    "v91": "bg_bl91", "v92": "bg_bl92", "location": "bg_location",
    "v280": "bg_insert_cycling", "v93": "bg_insert_cycling_weight",
    "orientation": "orientation",
}


def equal(a, b):
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(equal(a[k], b[k]) for k in a)
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)
    return a == b


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--dir", type=Path, required=True)
    args = parser.parse_args()
    path = args.dir / "2018/Dynblocks.dwg"
    data = path.read_bytes()
    if data[:6] != b"AC1032" or hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError(f"{path}: version or hash differs")
    reference = json.loads(subprocess.check_output(
        [args.dwgread, "-O", "minJSON", str(path)], stderr=subprocess.PIPE,
        timeout=120))["OBJECTS"]
    expected = {o["handle"][-1]: o for o in reference if o.get("object") in KINDS}
    if len(expected) != 8 or any(
            sum(o["object"] == kind for o in expected.values()) != 4 for kind in KINDS):
        raise ValueError("unexpected reference record inventory")
    rows = [json.loads(line) for line in subprocess.check_output(
        [args.probe, str(path)], stderr=subprocess.PIPE, timeout=120).splitlines()]
    actual = {o["handle"]: o for o in rows}
    if len(actual) != len(rows) or actual.keys() != expected.keys():
        raise ValueError("duplicate, missing or extra dynamic-block handles")
    for handle, row in actual.items():
        source = expected[handle]
        if not all(row.get(key) for key in ("eval", "element", "complete")):
            raise ValueError(f"{handle:X}: incomplete typed decode")
        fields = COMMON | (PARAMETER if row["kind"] == "BLOCKLINEARPARAMETER" else GRIP)
        for field, key in fields.items():
            if key not in source or not equal(row.get(field), source[key]):
                raise ValueError(f"{handle:X}: {field} differs from {key}")
        if row["kind"] == "BLOCKLINEARPARAMETER":
            groups = [source.get(f"prop{i}.connections", []) for i in range(1, 5)]
            if not equal(row["connections"], groups):
                raise ValueError(f"{handle:X}: property connections differ")
        elif not row.get("has_orientation"):
            raise ValueError(f"{handle:X}: missing grip orientation")
    print("AC1032: 4 linear parameters and 4 grips match LibreDWG")


if __name__ == "__main__":
    main()
