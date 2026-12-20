#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare independently generated ODA UCS records with LibreDWG."""
import argparse
import json
import math
from pathlib import Path
import shlex
import subprocess
import tempfile


VERSIONS = (
    ("R2000", "ACAD2000", "AC1015"), ("R2004", "ACAD2004", "AC1018"),
    ("R2007", "ACAD2007", "AC1021"), ("R2010", "ACAD2010", "AC1024"),
    ("R2013", "ACAD2013", "AC1027"), ("R2018", "ACAD2018", "AC1032"),
)
ORIGIN = (1.0, 2.0, 3.0)
X_AXIS = (0.0, 1.0, 0.0)
Y_AXIS = (0.0, 0.0, 1.0)


def run(args):
    return subprocess.run(args, check=True, capture_output=True, text=True,
                          timeout=90).stdout


def ref(handle):
    return handle[-1] if handle else 0


def compare(path, reader, dwgread, named_reference=False):
    rows = [shlex.split(line) for line in run([reader, "--ucs", str(path)]).splitlines()]
    objects = json.loads(run([dwgread, "-O", "JSON", str(path)]))["OBJECTS"]
    expected = {obj["name"]: obj for obj in objects if obj.get("object") == "UCS"}
    captured = {row[3]: row for row in rows if len(row) >= 4 and row[0] == "UCS"}
    names = {"BASE_UCS", "TEST_UCS"}
    if named_reference:
        names.add("NAMED_UCS")
    if len(rows) != len(names) or set(expected) != names or set(captured) != names:
        raise ValueError(f"{path}: unexpected UCS records")

    named = ref(expected["NAMED_UCS"]["handle"]) if named_reference else 0
    profiles = {
        "BASE_UCS": ((-1.0, -2.0, -3.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0),
                     0.0, 0, 0, 0, []),
        "TEST_UCS": (ORIGIN, X_AXIS, Y_AXIS, 4.5, 2, ref(expected["BASE_UCS"]["handle"]),
                     named, [(1, (7.0, 8.0, 9.0)), (3, (10.0, 11.0, 12.0))]),
    }
    if named_reference:
        profiles["NAMED_UCS"] = ((4.0, 5.0, 6.0), (1.0, 0.0, 0.0),
                                 (0.0, 1.0, 0.0), 0.0, 0, 0, 0, [])
    for name, (origin, x_axis, y_axis, elevation, ortho, base, named, options) in profiles.items():
        obj, row = expected[name], captured[name]
        _, handle, owner, _, *values = row
        if int(handle) != ref(obj["handle"]) or int(owner) != ref(obj["ownerhandle"]):
            raise ValueError(f"{path}: {name} identity mismatch")
        wanted = [*origin, *x_axis, *y_axis, elevation, ortho, 0, base, named, len(options)]
        for kind, point in options:
            wanted.extend([kind, *point])
        reference = [*obj["ucsorg"], *obj["ucsxdir"], *obj["ucsydir"],
                     obj["ucs_elevation"], obj["UCSORTHOVIEW"], ref(obj["xref"]),
                     ref(obj["base_ucs"]), ref(obj["named_ucs"]), len(obj.get("orthopts", []))]
        for option in obj.get("orthopts", []):
            reference.extend([option["type"], *option["pt"]])
        actual = list(map(float, values))
        if any(len(v) != len(wanted) or any(
                not math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-10)
                for a, b in zip(v, wanted)) for v in (actual, reference)):
            raise ValueError(f"{path}: {name} fields differ: {actual} / {reference}")


def main():
    import ezdxf

    parser = argparse.ArgumentParser()
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda-converter", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-ucs-oda-") as root:
        for dxf_version, oda_version, signature in VERSIONS:
            source, target = Path(root) / signature / "in", Path(root) / signature / "out"
            source.mkdir(parents=True)
            target.mkdir()
            doc = ezdxf.new(dxf_version)
            base = doc.ucs.new("BASE_UCS", dxfattribs={
                "origin": (-1, -2, -3), "xaxis": (1, 0, 0), "yaxis": (0, 1, 0)})
            doc.ucs.new("TEST_UCS", dxfattribs={
                "origin": ORIGIN, "xaxis": X_AXIS, "yaxis": Y_AXIS})
            doc.modelspace().add_line((0, 0), (1, 1))
            dxf = source / "ucs.dxf"
            doc.saveas(dxf)
            # ezdxf does not model these UCS table fields. Add documented DXF
            # groups to the named record before independent ODA conversion.
            text = dxf.read_text(encoding="utf-8")
            start = text.index("TEST_UCS")
            end = text.index("  0\n", start)
            fields = ("146\n4.5\n 79\n2\n 71\n1\n 13\n7.0\n 23\n8.0\n"
                      f" 33\n9.0\n 71\n3\n 13\n10.0\n 23\n11.0\n 33\n12.0\n346\n{base.dxf.handle}\n")
            dxf.write_text(text[:end] + fields + text[end:], encoding="utf-8")
            run([args.oda_converter, str(source), str(target), oda_version, "DWG", "0", "1"])
            path = target / "ucs.dwg"
            if path.read_bytes()[:6] != signature.encode():
                raise ValueError(f"{path}: wrong DWG version")
            compare(path, args.reader, args.dwgread)
    print(f"{len(VERSIONS)} ODA-generated UCS pairs match source and LibreDWG")


if __name__ == "__main__":
    main()
