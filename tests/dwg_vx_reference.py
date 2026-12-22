#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare fixed DWG type-71 callbacks with LibreDWG's minJSON output."""
import argparse
import hashlib
import json
import subprocess
import tempfile
from pathlib import Path


def absolute(handle):
    if (not isinstance(handle, list) or len(handle) not in (3, 4)
            or not all(isinstance(value, int) and value >= 0 for value in handle)
            or (len(handle) == 3 and handle[0] in (6, 8, 10, 12))):
        raise ValueError(f"invalid or unresolved LibreDWG handle {handle!r}")
    return handle[-1]


def reference(objects):
    result = {}
    for obj in objects:
        if obj.get("object") != "VX_TABLE_RECORD" or obj.get("type") != 71:
            continue
        handle = absolute(obj["handle"])
        if handle in result:
            raise ValueError(f"duplicate reference handle {handle}")
        result[handle] = (absolute(obj["ownerhandle"]), bool(obj["is_on"]),
                          absolute(obj["xref"]), absolute(obj["viewport"]),
                          absolute(obj["prev_entry"]), obj["name"].encode("utf-8"))
    return result


def callbacks(output):
    result = {}
    for line in output.splitlines():
        if not line.startswith("V "):
            continue
        fields = line.split(" ", 7)
        if len(fields) != 8:
            raise ValueError(f"invalid callback row {line!r}")
        handle, owner, enabled, xref, viewport, previous = map(int, fields[1:7])
        if handle in result or enabled not in (0, 1):
            raise ValueError(f"invalid callback handle or flag {line!r}")
        result[handle] = (owner, bool(enabled), xref, viewport, previous,
                          bytes.fromhex(fields[7]))
    return result


def compare(actual, expected):
    if not expected:
        raise ValueError("no fixed type-71 reference records")
    if actual != expected:
        differing = sorted(k for k in actual.keys() | expected.keys()
                           if actual.get(k) != expected.get(k))
        raise ValueError(f"fixed type-71 mismatch at handles {differing}")


def compare_resave(original, resaved):
    if not original:
        raise ValueError("no fixed type-71 source records")
    fields = ("owner", "enabled", "xref", "viewport", "previous", "name")
    differences = []
    for handle in sorted(original.keys() | resaved.keys()):
        if handle not in original or handle not in resaved:
            differences.append(f"{handle}: record added or lost")
            continue
        for field, before, after in zip(fields, original[handle], resaved[handle]):
            if before != after:
                differences.append(f"{handle}: {field} {before!r} -> {after!r}")
    if differences:
        raise ValueError("resave changed fixed type-71 records: " + "; ".join(differences))


def check_generated(probe, reader, oda=None):
    expected = {0x1000: (0x0B, False, 0, 0, 0, b""),
                0x1001: (0x0B, True, 0, 0, 0x1002, b"1"),
                0x1002: (0x0B, True, 0, 0, 0, b"")}
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        source, destination = root / "source", root / "resaved"
        source.mkdir()
        destination.mkdir()
        original = source / "fixed.dwg"
        subprocess.run([probe, "--generate", str(original)], check=True, timeout=60)

        def check(path):
            raw = subprocess.run([reader, "-O", "minJSON", str(path)],
                                 check=True, capture_output=True, timeout=90)
            observed = subprocess.run([probe, str(path)], check=True, capture_output=True,
                                      text=True, timeout=90)
            objects = json.loads(raw.stdout)["OBJECTS"]
            controls = [obj for obj in objects if obj.get("object") == "VX_CONTROL"]
            if (len(controls) != 1 or controls[0].get("type") != 70
                    or absolute(controls[0]["handle"]) != 0x0B
                    or [absolute(item) for item in controls[0]["entries"]] != list(expected)):
                raise ValueError("fixed type-71 control membership changed")
            records = reference(objects)
            compare(records, expected)
            compare(callbacks(observed.stdout), expected)
            return records

        before = check(original)
        if oda:
            subprocess.run([oda, str(source), str(destination), "ACAD2000", "DWG", "0", "1", "*.dwg"],
                           check=True, timeout=120)
            compare_resave(before, check(destination / "fixed.dwg"))


def check_manifest(manifest, probe, reader=None):
    """Check pinned ODA files against independently captured LibreDWG records."""
    manifest = Path(manifest)
    fixtures = json.loads(manifest.read_text(encoding="utf-8"))["fixtures"]
    if not fixtures:
        raise ValueError("empty fixture manifest")
    seen = set()
    for fixture in fixtures:
        name = fixture["file"]
        if Path(name).name != name or name in seen:
            raise ValueError(f"invalid or duplicate fixture name {name}")
        seen.add(name)
        path = manifest.parent / name
        data = path.read_bytes()
        if (hashlib.sha256(data).hexdigest() != fixture["sha256"]
                or data[:6] != fixture["version"].encode("ascii")):
            raise ValueError(f"fixture hash or version mismatch: {name}")
        expected = {int(handle): (*values[:-1], bytes.fromhex(values[-1]))
                    for handle, values in fixture["records"].items()}
        observed = subprocess.run([probe, str(path)], check=True, capture_output=True,
                                  text=True, timeout=90)
        compare(callbacks(observed.stdout), expected)
        if reader:
            raw = subprocess.run([reader, "-O", "minJSON", str(path)], check=True,
                                 capture_output=True, timeout=90)
            compare(reference(json.loads(raw.stdout)["OBJECTS"]), expected)
        print(f"{name}: {len(expected)} fixed type-71 records matched")


def self_test():
    objects = [{"object": "VX_TABLE_RECORD", "type": 71, "handle": [0, 1, 9],
                "ownerhandle": [4, 1, 8, 8], "is_on": 1, "xref": [5, 0, 0],
                "viewport": [4, 1, 7, 7], "prev_entry": [5, 0, 0], "name": "A"}]
    try:
        absolute([8, 0, 0])
    except ValueError:
        pass
    else:
        raise AssertionError("unresolved relative handle accepted")
    expected = reference(objects)
    actual = callbacks("V 9 8 1 0 7 0 41\n")
    compare(actual, expected)
    compare_resave(expected, actual)
    try:
        compare_resave(expected, {9: (8, False, 0, 7, 0, b"A")})
    except ValueError:
        pass
    else:
        raise AssertionError("resave flag change accepted")
    for bad in ("V 9 8 1 0 6 0 41\n", "V 9 8 1 0 7 0 42\n"):
        try:
            compare(callbacks(bad), expected)
        except ValueError:
            continue
        raise AssertionError("mismatch accepted")
    try:
        callbacks("V 9 8 1 0 7 0 41\nV 9 8 1 0 7 0 41\n")
    except ValueError:
        return
    raise AssertionError("duplicate accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--probe")
    parser.add_argument("--dwgread")
    parser.add_argument("--generated", action="store_true")
    parser.add_argument("--manifest", help="check pinned fixture hashes and records")
    parser.add_argument("--oda-converter")
    parser.add_argument("--compare-resave", action="store_true",
                        help="require two files to have identical fixed type-71 records")
    parser.add_argument("files", nargs="*")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    if args.manifest:
        if not args.probe or args.files or args.generated or args.compare_resave:
            parser.error("--manifest requires --probe without files or other modes")
        check_manifest(args.manifest, args.probe, args.dwgread)
        return
    if args.generated:
        if not args.probe or not args.dwgread or args.files:
            parser.error("--generated requires --probe and --dwgread without files")
        check_generated(args.probe, args.dwgread, args.oda_converter)
        return
    if not args.probe or not args.dwgread or not args.files:
        parser.error("--probe, --dwgread and at least one DWG are required")
    if args.compare_resave and len(args.files) != 2:
        parser.error("--compare-resave requires the original and resaved DWG")
    references = []
    for path in args.files:
        raw = subprocess.run([args.dwgread, "-O", "minJSON", path],
                             check=True, capture_output=True, timeout=90)
        observed = subprocess.run([args.probe, path], check=True, capture_output=True,
                                  text=True, timeout=90)
        expected = reference(json.loads(raw.stdout)["OBJECTS"])
        compare(callbacks(observed.stdout), expected)
        references.append(expected)
        print(f"{path}: {len(expected)} fixed type-71 records matched")
    if args.compare_resave:
        compare_resave(*references)
        print("Fixed type-71 records match across the resave")


if __name__ == "__main__":
    try:
        main()
    except ValueError as error:
        raise SystemExit(str(error)) from None
