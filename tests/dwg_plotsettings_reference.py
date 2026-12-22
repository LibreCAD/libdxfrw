#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare AC1021 PLOTSETTINGS fields with LibreDWG, using pinned local inputs."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess

WITNESSES = {
    "7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1": "blocks_and_tables_-_metric.dwg",
    "3c95e8a82d5c8c251483fabc61efa8ca904f4e4bc8c2fce4786d74e812284d07": "blocks_and_tables_-_imperial.dwg",
}
PLOT_FIELD_COUNT = 32


def capture(probe, path):
    output = subprocess.run([probe, str(path)], check=True, capture_output=True,
                            text=True, timeout=90).stdout
    records = {}
    for line in output.splitlines():
        fields = line.split("\t")
        key = int(fields[0])
        if key in records:
            raise ValueError(f"{path}: duplicate PLOTSETTINGS {key:x}")
        records[key] = parse_fields(fields, path)
    return records


def parse_fields(fields, path):
    if len(fields) != 2 + PLOT_FIELD_COUNT:
        raise ValueError(f"{path}: invalid PLOTSETTINGS row")
    return (int(fields[1]), *(bytes.fromhex(x).decode("utf-8") for x in fields[2:7]),
            *map(float, fields[7:32]), *map(int, fields[32:]))


def reference(objects):
    records = {}
    for obj in objects:
        if obj.get("object") != "PLOTSETTINGS":
            continue
        key = obj["handle"][-1]
        if key in records:
            raise ValueError(f"duplicate oracle PLOTSETTINGS {key:x}")
        records[key] = reference_fields(obj)
    return records


def reference_fields(obj):
    # These AC1021+ witnesses use handle slots rather than the legacy view name.
    return (obj.get("ownerhandle", [0])[-1], obj["printer_cfg_file"],
            obj["paper_size"], obj["canonical_media_name"], "", obj["stylesheet"],
            obj["plot_flags"], obj["left_margin"], obj["bottom_margin"],
            obj["right_margin"], obj["top_margin"], obj["paper_width"],
            obj["paper_height"], *obj["plot_origin"], obj["plot_paper_unit"],
            obj["plot_rotation_mode"], obj["plot_type"], *obj["plot_window_ll"],
            *obj["plot_window_ur"], obj["paper_units"], obj["drawing_units"],
            obj["std_scale_type"], obj["std_scale_factor"], *obj["paper_image_origin"],
            obj["shadeplot_type"], obj["shadeplot_reslevel"], obj["shadeplot_customdpi"],
            obj["plotview"][-1], obj["shadeplot"][-1])


def compare(actual, expected, path):
    if actual.keys() != expected.keys():
        raise ValueError(f"{path}: PLOTSETTINGS identities differ")
    for key, row in expected.items():
        other = actual[key]
        if len(row) != len(other):
            raise ValueError(f"{path}: PLOTSETTINGS {key:x} field count differs")
        for index, (a, b) in enumerate(zip(other, row)):
            if isinstance(b, (str, int)):
                equal = a == b
            else:
                equal = math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-12)
            if not equal:
                raise ValueError(f"{path}: PLOTSETTINGS {key:x} field {index}: {a!r} != {b!r}")
    return len(expected)


def check_comparator():
    expected = {12: (4, "page", 1.25)}
    if compare(expected, expected, "control") != 1:
        raise ValueError("valid comparator control failed")
    for changed in ({13: expected[12]}, {12: (4, "other", 1.25)}, {12: (4, "page", 2.5)},
                    {12: (4, "page")}):
        try:
            compare(changed, expected, "control")
        except ValueError:
            continue
        raise ValueError("comparator accepted changed fields")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe")
    parser.add_argument("--dwgread")
    parser.add_argument("--dir", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    check_comparator()
    if args.self_test:
        return
    if not (args.probe and args.dwgread and args.dir):
        parser.error("--probe, --dwgread and --dir are required")
    for digest, name in WITNESSES.items():
        path = args.dir / name
        data = path.read_bytes()
        if data[:6] != b"AC1021" or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"{path}: witness identity differs")
        result = subprocess.run([args.dwgread, "-O", "minJSON", str(path)],
                                check=True, capture_output=True, timeout=90)
        count = compare(capture(args.probe, path), reference(json.loads(result.stdout)["OBJECTS"]), path)
        if count != 1:
            raise ValueError(f"{path}: expected one PLOTSETTINGS, got {count}")
        print(f"{name}: {count} matched")


if __name__ == "__main__":
    main()
