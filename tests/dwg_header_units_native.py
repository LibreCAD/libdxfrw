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


def check(path, version, values, codec, dwgread, profile="unit"):
    keys = {"unit": KEYS,
            "flag": ("ORTHOMODE", "REGENMODE", "FILLMODE", "QTEXTMODE", "MIRRTEXT",
                     "LIMCHECK", "ATTMODE"),
            "more": ("PLINEGEN", "PSLTSCALE", "USRTIMER", "SKPOLY", "ANGDIR",
                     "SPLFRAME", "PLIMCHECK", "VISRETAIN", "DISPSILH")}[profile]
    if path.read_bytes()[:6] != version.encode("ascii"):
        raise AssertionError((path, "wrong version"))
    if len(values) != len(keys):
        raise AssertionError("profile width does not match field count")
    expected = dict(zip(keys, values))
    native = subprocess.run([dwgread, "-O", "JSON", str(path)],
                            check=True, capture_output=True, timeout=60)
    header = json.loads(native.stdout)["HEADER"]
    actual = {key: header.get(key) for key in keys}
    if actual != expected:
        raise AssertionError((path, "LibreDWG", actual, expected))
    read = subprocess.run([codec, f"--{profile}-header-read", str(path)],
                          check=True, capture_output=True, text=True, timeout=60)
    actual = dict(line.split("=", 1) for line in read.stdout.splitlines())
    if actual != {key: str(value) for key, value in expected.items()}:
        raise AssertionError((path, "libdxfrw", actual, expected))


def main():
    parser = argparse.ArgumentParser()
    for name in ("codec", "dwgread", "oda"):
        parser.add_argument("--" + name, required=True)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--flags", action="store_true")
    group.add_argument("--more-flags", action="store_true")
    args = parser.parse_args()
    profile = "more" if args.more_flags else "flag" if args.flags else "unit"
    profiles = (((0, 1, 0, 1, 0, 1, 0), (1, 0, 1, 0, 1, 0, 1),
                 (0, 0, 1, 1, 1, 0, 2), (1, 1, 0, 0, 0, 1, 2))
                if args.flags else
                ((0, 1, 0, 1, 0, 1, 0, 1, 0), (1, 0, 1, 0, 1, 0, 1, 0, 1),
                 (0, 0, 1, 1, 0, 0, 1, 1, 0)) if args.more_flags else VALUES)
    with tempfile.TemporaryDirectory(prefix="dwg-header-units-") as directory:
        root = Path(directory)
        incoming = root / "generated"
        incoming.mkdir()
        subprocess.run([args.codec, f"--{profile}-header-write", str(incoming)],
                       check=True, timeout=120)
        for version, year in VERSIONS:
            source, target = (root / (version + suffix) for suffix in ("-in", "-out"))
            source.mkdir()
            target.mkdir()
            for index, values in enumerate(profiles):
                path = incoming / f"{version}-{index}.dwg"
                check(path, version, values, args.codec, args.dwgread, profile)
                (source / path.name).write_bytes(path.read_bytes())
            subprocess.run([args.oda, str(source), str(target), f"ACAD{year}",
                            "DWG", "0", "1", "*.dwg"],
                           check=True, capture_output=True, timeout=180)
            for index, values in enumerate(profiles):
                path = target / f"{version}-{index}.dwg"
                if not path.is_file() or path.with_suffix(".dwg.err").exists():
                    raise AssertionError((path, "ODA rejected file"))
                check(path, version, values, args.codec, args.dwgread, profile)
    print("Six DWG versions pass LibreDWG and ODA resave checks")


if __name__ == "__main__":
    main()
