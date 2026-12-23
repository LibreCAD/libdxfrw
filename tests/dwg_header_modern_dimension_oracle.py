#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare modern dimension HEADER doubles with LibreDWG and ODA resaves."""
import argparse
import json
import math
from pathlib import Path
import shutil
import subprocess
import tempfile

KEYS = ("DIMFXL", "DIMJOGANG", "DIMALTMZF", "DIMMZF")
VALUES = ((1.25, 0.375, 2.5, 3.75), (4.5, 0.875, 1.25, 2.25), (0.0, 0.0, 1.0, 1.0))
VERSIONS = (("AC1021", 2007), ("AC1024", 2010), ("AC1027", 2013), ("AC1032", 2018))


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True, timeout=120).stdout


def check(codec, dwgread, path, version, values):
    if path.read_bytes()[:6] != version.encode("ascii"):
        raise AssertionError((path, "wrong DWG version"))
    native = json.loads(run(dwgread, "-O", "JSON", str(path)))["HEADER"]
    callback = dict(line.split("=", 1) for line in run(codec, "--read-2007" if version == "AC1021" else "--read", str(path)).splitlines())
    keys = KEYS[:2] if version == "AC1021" else KEYS
    expected = dict(zip(keys, values))
    for label, actual in (("LibreDWG", {key: native.get(key) for key in keys}),
                          ("callback", {key: float(value) for key, value in callback.items()})):
        if actual.keys() != expected.keys() or any(
                actual[key] is None or not math.isclose(actual[key], value, rel_tol=1e-12, abs_tol=1e-12)
                for key, value in expected.items()):
            raise AssertionError((label, path, actual, expected))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="modern-dimension-header-") as directory:
        root = Path(directory)
        generated = root / "generated"
        generated.mkdir()
        run(args.codec, "--write", str(generated))
        for version, year in VERSIONS:
            source, target = root / (version + "-in"), root / (version + "-out")
            source.mkdir()
            target.mkdir()
            for index, values in enumerate(VALUES):
                name = f"{version}-{index}.dwg"
                path = generated / name
                check(args.codec, args.dwgread, path, version, values)
                shutil.copyfile(path, source / name)
            run(args.oda, str(source), str(target), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
            for index, values in enumerate(VALUES):
                path = target / f"{version}-{index}.dwg"
                if not path.is_file() or path.with_suffix(".dwg.err").exists():
                    raise AssertionError((path, "ODA rejected file"))
                # ODA replaces a zero jog angle with its default of 45 degrees.
                normalized = (values[0], values[1] or math.pi / 4, values[2], values[3])
                check(args.codec, args.dwgread, path, version, normalized)
    print("12 generated DWGs and 12 ODA resaves passed")


if __name__ == "__main__":
    main()
