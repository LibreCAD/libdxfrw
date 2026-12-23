#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare modern dimension HEADER doubles with LibreDWG and ODA resaves."""
import argparse
from io import StringIO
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


def check_dxf(codec, root):
    import ezdxf
    from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    from ezdxf.sections.headervars import HEADER_VAR_MAP

    if ezdxf.__version__ != "1.4.4":
        raise AssertionError("requires ezdxf 1.4.4")
    source, output = (root / name for name in ("input.dxf", "output.dxf"))
    modes = ("ascii", "binary")
    signature = b"AutoCAD Binary DXF\r\n\x1a\0"
    keys = KEYS[:2]

    def inspect(path, mode, version, expected):
        data = path.read_bytes()
        if data.startswith(signature) != (mode == "binary"):
            raise AssertionError("wrong DXF encoding")
        tags = binary_tags_loader(data) if mode == "binary" else ascii_tags_loader(StringIO(data.decode("ascii")))
        actual, current, actual_version = {}, None, None
        for code, value in tags:
            if code == 9:
                current = value
            elif current == "$ACADVER":
                if code != 1:
                    raise AssertionError("wrong version group")
                actual_version, current = value, None
            elif current and current.startswith("$") and current[1:] in keys:
                if code != 40 or current[1:] in actual:
                    raise AssertionError(("wrong or duplicate group", current, code))
                actual[current[1:]] = float(value)
                current = None
        if actual_version != version or actual != expected:
            raise AssertionError(("ezdxf", version, actual_version, actual, expected))

    count = 0
    for version, _ in VERSIONS:
        for values in VALUES:
            expected = dict(zip(keys, values))
            for input_mode in modes:
                with source.open("wb" if input_mode == "binary" else "w",
                                 **({} if input_mode == "binary" else {"encoding": "ascii"})) as stream:
                    writer = (BinaryTagWriter if input_mode == "binary" else TagWriter)(stream, dxfversion=version)
                    if input_mode == "binary":
                        writer.write_signature()
                    writer.write_tag2(0, "SECTION")
                    writer.write_tag2(2, "HEADER")
                    writer.write_tag2(9, "$ACADVER")
                    writer.write_tag2(1, version)
                    for key, value in expected.items():
                        definition = HEADER_VAR_MAP["$" + key]
                        if definition.code != 40 or not definition.mindxf <= version <= definition.maxdxf:
                            raise AssertionError((key, version, definition))
                        writer.write_tag2(9, "$" + key)
                        writer.write_tag2(40, value)
                    writer.write_tag2(0, "ENDSEC")
                    writer.write_tag2(0, "EOF")
                inspect(source, input_mode, version, expected)
                for output_mode in modes:
                    result = run(codec, "--dxf", version, input_mode, output_mode, str(source), str(output))
                    actual = {key: float(value) for key, value in
                              (line.split("=", 1) for line in result.splitlines())}
                    if actual != expected:
                        raise AssertionError(("libdxfrw", actual, expected))
                    inspect(output, output_mode, version, expected)
                    count += 1
    print(f"{count} independent DXF conversions passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dxf", action="store_true")
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    if not args.dxf and not (args.dwgread and args.oda):
        parser.error("DWG mode requires --dwgread and --oda")
    with tempfile.TemporaryDirectory(prefix="modern-dimension-header-") as directory:
        root = Path(directory)
        if args.dxf:
            check_dxf(args.codec, root)
            return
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
