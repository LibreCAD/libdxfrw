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

import ezdxf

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


def compare(path, reader, dwgread):
    rows = [shlex.split(line) for line in run([reader, "--ucs", str(path)]).splitlines()]
    objects = json.loads(run([dwgread, "-O", "JSON", str(path)]))["OBJECTS"]
    expected = [obj for obj in objects if obj.get("object") == "UCS"]
    if len(rows) != 1 or len(expected) != 1:
        raise ValueError(f"{path}: expected one UCS, got {len(rows)}/{len(expected)}")
    kind, handle, owner, name, *values = rows[0]
    obj = expected[0]
    if (kind != "UCS" or int(handle) != ref(obj["handle"])
            or int(owner) != ref(obj["ownerhandle"]) or name != "TEST_UCS"
            or name != obj["name"]):
        raise ValueError(f"{path}: UCS identity mismatch")
    actual = list(map(float, values))
    wanted = [*ORIGIN, *X_AXIS, *Y_AXIS, 0.0, 0, 0, 0, 0, 0]
    reference = [*obj["ucsorg"], *obj["ucsxdir"], *obj["ucsydir"],
                 obj["ucs_elevation"], obj["UCSORTHOVIEW"], ref(obj["xref"]),
                 ref(obj["base_ucs"]), ref(obj["named_ucs"]), 0]
    if (len(actual) != len(wanted) or len(reference) != len(wanted)
            or any(not math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-10)
                   for a, b in zip(actual, wanted))
            or any(not math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-10)
                   for a, b in zip(reference, wanted))):
        raise ValueError(f"{path}: UCS fields differ: {actual} / {reference}")


def main():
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
            doc.ucs.new("TEST_UCS", dxfattribs={
                "origin": ORIGIN, "xaxis": X_AXIS, "yaxis": Y_AXIS})
            doc.modelspace().add_line((0, 0), (1, 1))
            doc.saveas(source / "ucs.dxf")
            run([args.oda_converter, str(source), str(target), oda_version, "DWG", "0", "1"])
            path = target / "ucs.dwg"
            if path.read_bytes()[:6] != signature.encode():
                raise ValueError(f"{path}: wrong DWG version")
            compare(path, args.reader, args.dwgread)
    print(f"{len(VERSIONS)} ODA-generated UCS records match source and LibreDWG")


if __name__ == "__main__":
    main()
