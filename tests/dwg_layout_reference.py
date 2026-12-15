#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned AC1024 LAYOUT fields with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import dwg_plotsettings_reference as plot

WITNESSES = {
    "52d14a7bdb946099d3cf16fd276d19bd8924348fd02b2ddd0003cd4f6b34cce7": ("architectural_example-imperial.dwg", 2),
    "45b419d0c7382eb271079b80c3237a52183f4fa09e7b495c3d7a65c6baa927dc": ("civil_example-imperial.dwg", 2),
    "854c8ebed8726add72ba4a9a2a19ba0d010372f5cadefb40e648cdf881cad858": ("mechanical_example-imperial.dwg", 2),
    "59876d9e1fa9f4d64304d6e7e35cbfafa127e0b5363b3afbe6ed48ef3d2e867d": ("title_block-arch.dwg", 2),
    "b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2": ("title_block-iso.dwg", 2),
    "edf22e187337e37d2083b26d6d00ce30ed78d2fd31d6bf0e9869902325ad3ab1": ("visualization_-_aerial.dwg", 3),
    "1a94d2412b7aac3c1c3ab6fdb2b62c4e8b031e5868ad45d2169f571bfc7cf8d4": ("visualization_-_condominium_with_skylight.dwg", 3),
    "0579e4b5746593ff41d9326e488b1faddc0f7cc10e7db5317fc1d5b86f0132c4": ("visualization_-_conference_room.dwg", 3),
    "fad5a9f95ac72c1ef572b2b69f831ee08492135acd5da5ff76af01b2ec506881": ("visualization_-_sun_and_sky_demo.dwg", 3),
}


def capture(probe, path):
    result = subprocess.run([probe, str(path)], check=True, capture_output=True,
                            text=True, timeout=90)
    records = {}
    for line in result.stdout.splitlines():
        fields = line.split("\t")
        if len(fields) < 35:
            raise ValueError(f"{path}: malformed LAYOUT row")
        n = int(fields[34])
        end = 35 + n
        if n < 0 or len(fields) != end + plot.PLOT_FIELD_COUNT:
            raise ValueError(f"{path}: malformed LAYOUT plot fields")
        key = int(fields[0])
        if key in records:
            raise ValueError(f"{path}: duplicate LAYOUT {key:x}")
        records[key] = (int(fields[1]), bytes.fromhex(fields[2]).decode("utf-8"),
                        *map(int, fields[3:5]), *map(float, fields[5:29]),
                        *map(int, fields[29:end]),
                        *plot.parse_fields([fields[0], fields[1], *fields[end:]], path)[1:])
    return records


def handle(value):
    return value[-1] if value else 0


def reference(objects):
    records = {}
    for obj in objects:
        if obj.get("object") != "LAYOUT":
            continue
        key = handle(obj["handle"])
        if key in records:
            raise ValueError(f"duplicate oracle LAYOUT {key:x}")
        viewports = obj.get("viewports", [])
        records[key] = (handle(obj.get("ownerhandle")), obj["layout_name"], obj["tab_order"],
                        obj["layout_flags"], *obj["INSBASE"], *obj["UCSORG"],
                        *obj["UCSXDIR"], *obj["UCSYDIR"], *obj["EXTMIN"], *obj["EXTMAX"],
                        *obj["LIMMIN"], *obj["LIMMAX"], obj["ucs_elevation"], obj["UCSORTHOVIEW"],
                        len(viewports), handle(obj.get("block_header")),
                        handle(obj.get("active_viewport")), handle(obj.get("base_ucs")),
                        handle(obj.get("named_ucs")), len(viewports), *map(handle, viewports),
                        *plot.reference_fields({
                            **{k.removeprefix("plotsettings."): v for k, v in obj.items()
                               if k.startswith("plotsettings.")},
                            "ownerhandle": obj.get("ownerhandle", [0]),
                        })[1:])
    return records


def compare(actual, expected, path):
    if actual.keys() != expected.keys():
        raise ValueError(f"{path}: LAYOUT identities differ")
    for key, row in expected.items():
        other = actual[key]
        if len(row) != len(other):
            raise ValueError(f"{path}: LAYOUT {key:x} field count differs")
        for index, (a, b) in enumerate(zip(other, row)):
            equal = a == b if isinstance(b, (str, int)) else math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-12)
            if not equal:
                raise ValueError(f"{path}: LAYOUT {key:x} field {index}: {a!r} != {b!r}")
    return len(expected)


def check_comparator():
    expected = {12: (4, "Model", 1.25)}
    if compare(expected, expected, "control") != 1:
        raise ValueError("valid comparator control failed")
    for changed in ({13: expected[12]}, {12: (4, "other", 1.25)},
                    {12: (4, "Model", 2.5)}, {12: (4, "Model")}):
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
    for digest, (name, count) in WITNESSES.items():
        path = args.dir / name
        data = path.read_bytes()
        if data[:6] != b"AC1024" or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"{path}: witness identity differs")
        result = subprocess.run([args.dwgread, "-O", "minJSON", str(path)],
                                check=True, capture_output=True, timeout=90)
        matched = compare(capture(args.probe, path), reference(json.loads(result.stdout)["OBJECTS"]), path)
        if matched != count:
            raise ValueError(f"{path}: expected {count} LAYOUT records, got {matched}")
        print(f"{name}: {matched} matched")


if __name__ == "__main__":
    main()
