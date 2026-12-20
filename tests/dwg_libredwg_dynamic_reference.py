#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare bounded AC1032 dynamic-block fields with LibreDWG."""
import argparse
import hashlib
import io
import json
import math
from pathlib import Path
import subprocess

SHA256 = "95cc558d02a2596d13ce2a8da30e22c734a5fba7e0ba990fcf203955674c7f88"
KINDS = {"BLOCKLINEARPARAMETER": 4, "BLOCKLINEARGRIP": 4,
         "BLOCKSTRETCHACTION": 9, "BLOCKFLIPACTION": 4, "EVALUATION_GRAPH": 6}
ACTIONS = {"BLOCKSTRETCHACTION", "BLOCKFLIPACTION"}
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


def dxf_actions(data):
    """Read the action groups that minJSON omits or gives ambiguous names."""
    records = []
    current = None
    lines = iter(io.BytesIO(data))
    for code in lines:
        value = next(lines).rstrip(b"\r\n").decode("utf-8")
        code = int(code)
        if code == 0:
            current = [] if value in ACTIONS else None
            if current is not None:
                current.append((0, value))
                records.append(current)
        elif current is not None:
            current.append((code, value))
    result = {}
    for groups in records:
        handle = int(next(value for code, value in groups if code == 5), 16)
        if handle in result:
            raise ValueError("duplicate DXF action handle")
        result[handle] = groups
    return result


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
    if len(expected) != sum(KINDS.values()) or any(
            sum(o["object"] == kind for o in expected.values()) != count
            for kind, count in KINDS.items()):
        raise ValueError("unexpected reference record inventory")
    actions = dxf_actions(subprocess.check_output(
        [args.dwgread, "-O", "DXF", str(path)], stderr=subprocess.PIPE, timeout=120))
    if actions.keys() != {h for h, o in expected.items() if o["object"] in ACTIONS}:
        raise ValueError("unexpected DXF action inventory")
    rows = [json.loads(line) for line in subprocess.check_output(
        [args.probe, str(path)], stderr=subprocess.PIPE, timeout=120).splitlines()]
    actual = {o["handle"]: o for o in rows}
    if len(actual) != len(rows) or actual.keys() != expected.keys():
        raise ValueError("duplicate, missing or extra dynamic-block handles")
    by_handle = {o["handle"][-1]: o for o in reference if o.get("handle")}
    if len(by_handle) != sum(bool(o.get("handle")) for o in reference):
        raise ValueError("duplicate reference handles")
    graph_nodes = set()
    graph_sizes = [0, 0]
    for handle, row in actual.items():
        source = expected[handle]
        if row["kind"] != source["object"] or row["owner"] != source["ownerhandle"][-1]:
            raise ValueError(f"{handle:X}: type or owner differs")
        if row["kind"] == "EVALUATION_GRAPH":
            nodes = [[n["id"], n["edge_flags"], n["nextid"], n["evalexpr"][-1], *n["node"]]
                     for n in source["nodes"]]
            edge_keys = ["id", "nextid", "incoming_edge", "source_node", "destination_node"]
            edge_keys += [f"out_edge[{i}]" for i in range(5)]
            edges = [[e[k] for k in edge_keys] for e in source["edges"]]
            if (row["v96"] != source["first_nodeid"]
                    or row["v97"] != source["first_nodeid_copy"]
                    or row["nodes"] != nodes or row["edges"] != edges):
                raise ValueError(f"{handle:X}: evaluation graph differs")
            graph_nodes.update((handle, n[3]) for n in row["nodes"])
            graph_sizes[0] += len(nodes)
            graph_sizes[1] += len(edges)
            continue
        if not all(row.get(key) for key in ("eval", "element", "complete")):
            raise ValueError(f"{handle:X}: incomplete typed decode")
        if row["kind"] in ACTIONS:
            groups = actions[handle]
            group = lambda code: next(value for key, value in groups if key == code)
            count = 2 if row["kind"] == "BLOCKSTRETCHACTION" else 4
            fields = {key: value for key, value in COMMON.items() if key != "name"}
            action_fields = {
                "name": group(300), "location": source["display_location"],
                "deps": [item[-1] for item in source.get("deps", [])],
                "actions": source.get("actions", []),
                "connection_codes": [int(group(i)) for i in range(92, 92 + count)],
                "connection_names": [group(i) for i in range(301, 301 + count)],
            }
            if row["kind"] == "BLOCKSTRETCHACTION":
                action_fields.update(
                    points=[[*point, 0] for point in source.get("pts", [])],
                    handles=[item["hdl"][-1] for item in source.get("hdls", [])],
                    handle_indexes=[item["indexes"] for item in source.get("hdls", [])],
                    codes=[item["bl95"] for item in source.get("codes", [])],
                    code_indexes=[item["indexes"] for item in source.get("codes", [])],
                    offset_x=float(group(140)), offset_y=float(group(141)))
                if not equal(action_fields["offset_y"], source["angle_offset"]):
                    raise ValueError(f"{handle:X}: independent angle representations differ")
            for field, value in action_fields.items():
                if not equal(row.get(field), value):
                    raise ValueError(f"{handle:X}: {field} differs")
        else:
            fields = COMMON | (PARAMETER if row["kind"] == "BLOCKLINEARPARAMETER" else GRIP)
        for field, key in fields.items():
            if key not in source or not equal(row.get(field), source[key]):
                raise ValueError(f"{handle:X}: {field} differs from {key}")
        if row["kind"] == "BLOCKLINEARPARAMETER":
            groups = [source.get(f"prop{i}.connections", []) for i in range(1, 5)]
            if not equal(row["connections"], groups):
                raise ValueError(f"{handle:X}: property connections differ")
        elif row["kind"] == "BLOCKLINEARGRIP" and not row.get("has_orientation"):
            raise ValueError(f"{handle:X}: missing grip orientation")
    if graph_sizes != [83, 78]:
        raise ValueError(f"unexpected graph sizes {graph_sizes}")
    linked = 0
    for handle, row in actual.items():
        if row["kind"] == "EVALUATION_GRAPH":
            continue
        if ((row["owner"], handle) not in graph_nodes
                or by_handle.get(row["owner"], {}).get("object") != "EVALUATION_GRAPH"):
            raise ValueError(f"{handle:X}: missing owning evaluation graph node")
        if row["kind"] in ACTIONS:
            if any(ref not in by_handle for ref in row["deps"] + row["handles"]):
                raise ValueError(f"{handle:X}: unresolved source dependency")
        linked += 1
    if linked != 21:
        raise ValueError("unexpected linked record count")
    print("AC1032: 21 dynamic records and 6 evaluation graphs match LibreDWG")


if __name__ == "__main__":
    main()
