#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the authored variable-width DWG fixtures and optional LibreDWG readback."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")


def read_ezdxf(path):
    import ezdxf
    doc = ezdxf.readfile(path)
    poly, = doc.modelspace().query("LWPOLYLINE")
    points = list(poly.get_points("xyseb"))
    row = [poly.dxf.flags, poly.dxf.elevation, poly.dxf.thickness,
           poly.dxf.const_width, *poly.dxf.extrusion, len(points), len(points)]
    for point in points:
        row.extend((*point, 0))
    print(json.dumps({"version": doc.dxfversion, "row": [float(value) for value in row]}))


def rows(output):
    return [tuple(map(float, line.split()[1:]))
            for line in output.splitlines() if line.startswith("W ")]


def main():
    from dwg_basic_geometry_witness import compare, compare_polylines
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--version", required=True, choices=("AC1015", "AC1018"))
    parser.add_argument("--dwgread")
    parser.add_argument("--oracle-python")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    path = root / "tests/fixtures/dwg" / ("lwpolyline_width_" + args.version + ".dwg")
    registry = json.loads((root / "metadata/fixture-registry.json").read_text())
    row, = (r for r in registry["fixtures"] if r["path"] == path.relative_to(root).as_posix())
    data = path.read_bytes()
    if (data[:6] != args.version.encode() or len(data) != row["size"]
            or hashlib.sha256(data).hexdigest() != row["sha256"]):
        raise ValueError(f"{path}: fixture identity differs")

    # Values are authored in fixtures/generators/lwpolyline_width.cs.
    expected = (1, 7, 0.5, 0, 0, 0, 1, 3, 3,
                1, 2, 0.25, 0.5, 0.5, 0,
                4, 6, 0.75, 1, -0.25, 0,
                8, 3, 1.25, 1.5, 0, 0)
    output = subprocess.check_output([args.reader, str(path)], text=True, timeout=90)
    compare({"W": rows(output)}, {"W": [expected]}, path, {"W": 1})
    if args.dwgread:
        compare_polylines(args.reader, args.dwgread, path, 1)
    with tempfile.TemporaryDirectory(prefix="lwpolyline-width-") as directory:
        for target in VERSIONS:
            for encoding in ("ascii", "binary"):
                output_path = Path(directory) / (target + "-" + encoding + ".dxf")
                projected = subprocess.check_output(
                    [args.reader, str(path), "--project", str(output_path), encoding, target],
                    text=True, timeout=90)
                compare({"W": rows(projected)}, {"W": [expected]}, path, {"W": 1})
                readback = subprocess.check_output(
                    [args.reader, "--read-dxf", str(output_path), target], text=True, timeout=90)
                compare({"W": rows(readback)}, {"W": [expected]}, encoding, {"W": 1})
                if args.oracle_python:
                    independent = subprocess.check_output(
                        [args.oracle_python, "-I", "-B", __file__, "--read-ezdxf", str(output_path)],
                        text=True, timeout=90)
                    reference = json.loads(independent)
                    if reference["version"] != target:
                        raise ValueError(f"ezdxf: expected {target}, got {reference['version']}")
                    compare({"W": [tuple(reference["row"])]}, {"W": [expected]},
                            "ezdxf " + encoding, {"W": 1})
        for target in VERSIONS:
            output_path = Path(directory) / (target + ".dwg")
            subprocess.run([args.reader, str(path), "--project-dwg", str(output_path), target],
                           check=True, stdout=subprocess.PIPE, timeout=90)
            if output_path.read_bytes()[:6] != target.encode():
                raise ValueError(f"{target}: output version differs")
            readback = subprocess.check_output([args.reader, str(output_path)], text=True, timeout=90)
            compare({"W": rows(readback)}, {"W": [expected]}, target, {"W": 1})
            if args.dwgread:
                compare_polylines(args.reader, args.dwgread, output_path, 1)
    print(f"{args.version}: variable widths and bulges match authored values"
          + (" and LibreDWG" if args.dwgread else "")
          + "; six DWG and ASCII/binary DXF versions match"
          + (" ezdxf" if args.oracle_python else ""))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--read-ezdxf":
        read_ezdxf(sys.argv[2])
    else:
        main()
