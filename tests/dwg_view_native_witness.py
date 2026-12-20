#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check named VIEW and VPORT fields through native ODA resave."""
import argparse
import json
import math
from pathlib import Path
import shlex
import subprocess
import tempfile

from dwg_ucs_oda_witness import VERSIONS, run
from dwg_view_table_witness import handle, reference


def compare_native(path, reader, dwgread):
    rows = [shlex.split(line) for line in run([reader, "--views", str(path)]).splitlines()]
    objects = json.loads(run([dwgread, "-O", "JSON", str(path)]))["OBJECTS"]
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
        source, target = (Path(root) / name for name in ("in", "out"))
        source.mkdir()
        target.mkdir()
        run([args.writer, str(source)])
        identities = {}
        for _, _, version in VERSIONS:
            path = source / (version + ".dwg")
            if path.read_bytes()[:6] != version.encode():
                raise ValueError(f"{path}: wrong DWG version")
            identities[version] = compare_native(path, args.reader, args.dwgread)
        subprocess.run([args.oda_converter, str(source), str(target), "ACAD2018",
                        "DWG", "0", "1"], check=True, timeout=180, capture_output=True)
        for _, _, version in VERSIONS:
            path = target / (version + ".dwg")
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected {version}")
            if compare_native(path, args.reader, args.dwgread) != identities[version]:
                raise ValueError(f"{path}: record identities changed")
    print("Six DWG versions: named VIEW and VPORT fields survive ODA resave")


if __name__ == "__main__":
    main()
