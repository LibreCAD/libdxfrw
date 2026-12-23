#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check named VIEW and VPORT fields through native ODA resave."""
import argparse
import copy
import json
import math
from pathlib import Path
import shlex
import subprocess
import tempfile

from dwg_ucs_oda_witness import VERSIONS, run
from dwg_view_table_witness import handle, reference


def check_table_graph(path, objects, resaved):
    """Verify ownership, unique control membership and reference roles."""
    def target(ref, role):
        if not ref or ref[0] != role:
            raise ValueError(f"{path}: expected handle role {role}, got {ref}")
        return handle(ref)

    def one(kind):
        found = [obj for obj in objects if obj.get("object") == kind]
        if len(found) != 1:
            raise ValueError(f"{path}: expected one {kind}, got {len(found)}")
        return found[0]

    ucs_control = one("UCS_CONTROL")
    ucs = [obj for obj in objects if obj.get("object") == "UCS"]
    if {obj["name"] for obj in ucs} != {"BASE_UCS", "NAMED_UCS"} or len(ucs) != 2:
        raise ValueError(f"{path}: unexpected UCS records")
    ucs_handles = {obj["name"]: handle(obj["handle"]) for obj in ucs}
    if len(set(ucs_handles.values())) != 2 or 0 in ucs_handles.values():
        raise ValueError(f"{path}: invalid UCS identities")

    by_handle = {handle(obj["handle"]): obj for obj in objects if obj.get("handle")}
    modern = path.read_bytes()[:6] not in (b"AC1015", b"AC1018")

    def check_default_visual_style(style):
        roots = [obj for obj in objects if obj.get("object") == "DICTIONARY"
                 and target(obj["ownerhandle"], 4) == 0]
        if len(roots) != 1:
            raise ValueError(f"{path}: missing root dictionary")
        root = roots[0]
        dictionary = by_handle.get(target(root["items"]["ACAD_VISUALSTYLE"], 2))
        if (not dictionary or dictionary.get("object") != "DICTIONARY"
                or target(dictionary["ownerhandle"], 4) != handle(root["handle"])
                or target(dictionary["items"]["2dWireframe"], 2) != style):
            raise ValueError(f"{path}: default visual style dictionary differs")
        obj = by_handle.get(style)
        if (not obj or obj.get("object") != "VISUALSTYLE"
                or target(obj["ownerhandle"], 4) != handle(dictionary["handle"])):
            raise ValueError(f"{path}: invalid default visual style target")

    for kind, control, records in (
            ("UCS", ucs_control, ucs),
            ("VIEW", one("VIEW_CONTROL"),
             [obj for obj in objects if obj.get("object") == "VIEW"]),
            ("VPORT", one("VPORT_CONTROL"),
             [obj for obj in objects if obj.get("object") == "VPORT"])):
        control_handle = handle(control["handle"])
        entries = [target(ref, 2) for ref in control["entries"]]
        identities = [handle(obj["handle"]) for obj in records]
        if (len(set(entries)) != len(entries) or len(set(identities)) != len(identities)
                or sorted(entries) != sorted(identities)):
            raise ValueError(f"{path}: {kind} control membership differs")
        for obj in records:
            if target(obj["ownerhandle"], 4) != control_handle:
                raise ValueError(f"{path}: {kind} owner differs")
            if target(obj["xref"], 5) != 0:
                raise ValueError(f"{path}: unexpected {kind} xref")
            if kind == "UCS":
                if target(obj["base_ucs"], 5) or target(obj["named_ucs"], 5):
                    raise ValueError(f"{path}: unexpected nested UCS reference")
            else:
                if modern and not {"background", "visualstyle", "sun"} <= obj.keys():
                    raise ValueError(f"{path}: missing {kind} resource fields")
                for field, name in (("base_ucs", "BASE_UCS"), ("named_ucs", "NAMED_UCS")):
                    if target(obj[field], 5) != ucs_handles[name]:
                        raise ValueError(f"{path}: {kind} {field} differs")
                for field, role in (("background", 4), ("visualstyle", 5), ("sun", 3)):
                    if field not in obj:
                        continue
                    value = target(obj[field], role)
                    # ODA supplies the default 2dWireframe style on resave.
                    if field == "visualstyle" and resaved:
                        if not value:
                            raise ValueError(f"{path}: missing default visual style")
                        check_default_visual_style(value)
                    elif value:
                        raise ValueError(f"{path}: unexpected {kind} {field}")
                if "livesection" in obj and target(obj["livesection"], 4):
                    raise ValueError(f"{path}: unexpected {kind} livesection")
    return ucs_handles


def check_rejections(path, objects, resaved):
    """Ensure graph checks reject broken ownership, membership and roles."""
    for mutation in ("membership", "owner", "role", "target"):
        altered = copy.deepcopy(objects)
        view = next(obj for obj in altered if obj.get("object") == "VIEW")
        if mutation == "membership":
            control = next(obj for obj in altered if obj.get("object") == "VIEW_CONTROL")
            control["entries"].clear()
        elif mutation == "owner":
            view["ownerhandle"][-1] = 0
        elif mutation == "role":
            view["named_ucs"][0] = 4
        else:
            view["named_ucs"] = list(view["base_ucs"])
        try:
            check_table_graph(path, altered, resaved)
        except ValueError:
            continue
        raise ValueError(f"{path}: {mutation} corruption was accepted")


def compare_native(path, reader, dwgread, resaved=False):
    rows = [shlex.split(line) for line in run([reader, "--views", str(path)]).splitlines()]
    objects = json.loads(run([dwgread, "-O", "JSON", str(path)]))["OBJECTS"]
    check_table_graph(path, objects, resaved)
    if path.read_bytes()[:6] == b"AC1027":
        check_rejections(path, objects, resaved)
    resources = [shlex.split(line) for line in run(
        [reader, "--view-resources", str(path)]).splitlines()]
    for row in resources:
        kind, key, owner, name, *values = row
        obj, = [obj for obj in objects if obj.get("object") == kind
                and handle(obj["handle"]) == int(key)]
        wanted = [handle(obj.get(field, [])) for field in
                  ("background", "visualstyle", "sun", "livesection")]
        if (name != obj["name"] or int(owner) != handle(obj["ownerhandle"])
                or list(map(int, values)) != wanted):
            raise ValueError(f"{path}: {kind} resource callback differs")
    if len(resources) != 3:
        raise ValueError(f"{path}: missing resource callbacks")
    identities = {}
    for kind, name, width in (("VIEW", "TEST_VIEW", 20), ("VPORT", "TEST_VPORT", 1.5),
                              ("VPORT", "*ACTIVE", 1.5)):
        selected = [row for row in rows if row[0] == kind and row[3] == name]
        expected = [obj for obj in objects if obj.get("object") == kind and obj.get("name") == name]
        if len(selected) != 1 or len(expected) != 1:
            raise ValueError(f"{path}: missing or duplicate {name}")
        row, obj = selected[0], expected[0]
        if int(row[1]) != handle(obj["handle"]) or int(row[2]) != handle(obj["ownerhandle"]):
            raise ValueError(f"{path}: {name} identity differs")
        wanted = [1, 2, 0, 3, 4, 5, 0, 0, 1, 10, width, 50, 0, 0, 30, 5, 0]
        for values in (list(map(float, row[4:])), reference(obj)):
            if len(values) != len(wanted) or any(
                    not math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-10)
                    for a, b in zip(values, wanted)):
                raise ValueError(f"{path}: {name} fields differ: {values} != {wanted}")
        identities[name] = (row[1], row[2])
    ucs = {obj["name"]: handle(obj["handle"]) for obj in objects if obj.get("object") == "UCS"}
    if set(ucs) != {"BASE_UCS", "NAMED_UCS"} or ucs["BASE_UCS"] == ucs["NAMED_UCS"]:
        raise ValueError(f"{path}: distinct UCS records missing")
    ucs_rows = [shlex.split(line) for line in run([reader, "--view-ucs", str(path)]).splitlines()]
    for kind, name in (("VIEW", "TEST_VIEW"), ("VPORT", "TEST_VPORT"), ("VPORT", "*ACTIVE")):
        rows = [row for row in ucs_rows if row[0] == kind and row[3] == name]
        obj = next(obj for obj in objects if obj.get("object") == kind and obj.get("name") == name)
        if len(rows) != 1:
            raise ValueError(f"{path}: missing {name} UCS")
        flag = obj["associated_ucs"] if kind == "VIEW" else obj["UCSVP"]
        wanted = [1, 7, 8, 9, 1, 0, 0, 0, 1, 0, 2.5, 3, ucs["BASE_UCS"], ucs["NAMED_UCS"]]
        reference_values = [flag, *obj["ucsorg"], *obj["ucsxdir"], *obj["ucsydir"],
                            obj["ucs_elevation"], obj["UCSORTHOVIEW"],
                            handle(obj["base_ucs"]), handle(obj["named_ucs"])]
        for values in (list(map(float, rows[0][4:])), reference_values):
            if len(values) != len(wanted) or any(
                    not math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-10)
                    for a, b in zip(values, wanted)):
                raise ValueError(f"{path}: {name} UCS differs: {values} != {wanted}")
    return identities


def main():
    parser = argparse.ArgumentParser()
    for name in ("writer", "reader", "dwgread", "oda-converter"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-view-native-") as root:
        source = Path(root) / "in"
        source.mkdir()
        run([args.writer, str(source)])
        for _, year, version in VERSIONS:
            path = source / (version + ".dwg")
            if path.read_bytes()[:6] != version.encode():
                raise ValueError(f"{path}: wrong DWG version")
            identities = compare_native(path, args.reader, args.dwgread)
            incoming = Path(root) / (version + "-in")
            outgoing = Path(root) / (version + "-out")
            incoming.mkdir()
            outgoing.mkdir()
            (incoming / path.name).write_bytes(path.read_bytes())
            subprocess.run([args.oda_converter, str(incoming), str(outgoing), year,
                            "DWG", "0", "1", "*.dwg"], check=True,
                           timeout=180, capture_output=True)
            path = outgoing / path.name
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected {version}")
            if path.read_bytes()[:6] != version.encode():
                raise ValueError(f"{path}: ODA changed the requested version")
            if compare_native(path, args.reader, args.dwgread, resaved=True) != identities:
                raise ValueError(f"{path}: record identities changed")
    print("Six DWG versions: named VIEW and VPORT fields survive ODA resave")


if __name__ == "__main__":
    main()
