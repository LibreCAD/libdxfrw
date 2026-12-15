#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned local AC1024 class tables with independent LibreDWG output."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

# Local witnesses are not redistributed. Pin both identity and class count.
WITNESSES = {
    "52d14a7bdb946099d3cf16fd276d19bd8924348fd02b2ddd0003cd4f6b34cce7": (60, 7),
    "45b419d0c7382eb271079b80c3237a52183f4fa09e7b495c3d7a65c6baa927dc": (38, 12),
    "854c8ebed8726add72ba4a9a2a19ba0d010372f5cadefb40e648cdf881cad858": (25, 6),
    "59876d9e1fa9f4d64304d6e7e35cbfafa127e0b5363b3afbe6ed48ef3d2e867d": (21, 1),
    "b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2": (21, 1),
    "edf22e187337e37d2083b26d6d00ce30ed78d2fd31d6bf0e9869902325ad3ab1": (22, 1),
    "1a94d2412b7aac3c1c3ab6fdb2b62c4e8b031e5868ad45d2169f571bfc7cf8d4": (36, 3),
    "0579e4b5746593ff41d9326e488b1faddc0f7cc10e7db5317fc1d5b86f0132c4": (37, 3),
    "fad5a9f95ac72c1ef572b2b69f831ee08492135acd5da5ff76af01b2ec506881": (40, 2),
}
COUNTS = {digest: counts[0] for digest, counts in WITNESSES.items()}
FIELDS = ("number", "dxfname", "cppname", "appname", "proxyflag",
          "num_instances", "is_zombie", "item_class_id", "dwg_version", "maint_version")


def run(command):
    return subprocess.run(command, check=True, capture_output=True, text=True,
                          timeout=30).stdout


def capture(reader, path):
    lines = run([reader, str(path)]).splitlines()
    if not lines or lines[0] != "status\t2\t1":
        raise ValueError(f"{path}: incomplete class report")
    result = []
    for ordinal, line in enumerate(lines[1:]):
        fields = line.split("\t")
        if len(fields) != 12 or int(fields[0]) != ordinal or fields[-1] != "1":
            raise ValueError(f"{path}: invalid class row {ordinal}")
        result.append((int(fields[1]), *(bytes.fromhex(v).decode("utf-8") for v in fields[2:5]),
                       *map(int, fields[5:-1])))
    return result


def compare(actual, reference, count, path):
    if len(actual) != count or len(reference) != count:
        raise ValueError(f"{path}: expected {count} classes, got {len(actual)}/{len(reference)}")
    for ordinal, (row, other) in enumerate(zip(actual, reference)):
        if row != other:
            raise ValueError(f"{path}: class {ordinal} differs: {row!r} != {other!r}")


def find_witnesses(directory):
    found = {}
    for path in sorted(directory.glob("*.dwg")):
        with path.open("rb") as stream:
            if stream.read(6) != b"AC1024":
                continue
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if digest in COUNTS:
            found.setdefault(digest, path)
    missing = COUNTS.keys() - found.keys()
    if missing:
        raise SystemExit(f"Missing pinned AC1024 witnesses: {', '.join(sorted(missing))}")
    return found


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--dir", type=Path, required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    found = find_witnesses(args.dir)
    for digest, path in found.items():
        actual = capture(args.reader, path)
        classes = json.loads(run([args.dwgread, "-O", "JSON", str(path)]))["CLASSES"]
        reference = [tuple(row[field] for field in FIELDS) for row in classes]
        compare(actual, reference, COUNTS[digest], path)
    print(f"{len(found)} AC1024 files, {sum(COUNTS.values())} ordered class records match LibreDWG")


if __name__ == "__main__":
    main()
