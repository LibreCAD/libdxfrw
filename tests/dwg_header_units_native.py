#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify unit HEADER fields in generated DWGs and ODA same-version resaves."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

VERSIONS = (("AC1015", 2000), ("AC1018", 2004), ("AC1021", 2007),
            ("AC1024", 2010), ("AC1027", 2013), ("AC1032", 2018))
KEYS = ("LUNITS", "LUPREC", "AUNITS", "AUPREC")
VALUES = ((2, 4, 0, 2), (1, 0, 1, 8), (3, 8, 2, 0), (4, 1, 3, 7),
          (5, 7, 4, 1), (2, 2, 0, 6), (3, 3, 1, 5), (4, 5, 2, 4), (5, 6, 3, 3))


def check(path, version, values, codec, dwgread):
    if path.read_bytes()[:6] != version.encode("ascii"):
        raise AssertionError((path, "wrong version"))
    expected = dict(zip(KEYS, values))
    native = subprocess.run([dwgread, "-O", "JSON", str(path)],
                            check=True, capture_output=True, timeout=60)
    header = json.loads(native.stdout)["HEADER"]
    actual = {key: header.get(key) for key in KEYS}
    if actual != expected:
        raise AssertionError((path, "LibreDWG", actual, expected))
    read = subprocess.run([codec, "--unit-header-read", str(path)],
                          check=True, capture_output=True, text=True, timeout=60)
    actual = dict(line.split("=", 1) for line in read.stdout.splitlines())
    if actual != {key: str(value) for key, value in expected.items()}:
        raise AssertionError((path, "libdxfrw", actual, expected))


def main():
    parser = argparse.ArgumentParser()
    for name in ("codec", "dwgread", "oda"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="dwg-header-units-") as directory:
        root = Path(directory)
        incoming = root / "generated"
        incoming.mkdir()
        subprocess.run([args.codec, "--unit-header-write", str(incoming)],
                       check=True, timeout=120)
        for version, year in VERSIONS:
            source, target = (root / (version + suffix) for suffix in ("-in", "-out"))
            source.mkdir()
            target.mkdir()
            for index, values in enumerate(VALUES):
                path = incoming / f"{version}-{index}.dwg"
                check(path, version, values, args.codec, args.dwgread)
                (source / path.name).write_bytes(path.read_bytes())
            subprocess.run([args.oda, str(source), str(target), f"ACAD{year}",
                            "DWG", "0", "1", "*.dwg"],
                           check=True, capture_output=True, timeout=180)
            for index, values in enumerate(VALUES):
                path = target / f"{version}-{index}.dwg"
                if not path.is_file() or path.with_suffix(".dwg.err").exists():
                    raise AssertionError((path, "ODA rejected file"))
                check(path, version, values, args.codec, args.dwgread)
    print("Six DWG versions and nine value sets pass LibreDWG and ODA resave checks")


if __name__ == "__main__":
    main()
