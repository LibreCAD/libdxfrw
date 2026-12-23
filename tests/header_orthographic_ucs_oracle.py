#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check orthographic UCS HEADER origins against independent wire readers."""
import argparse
from io import StringIO
import json
from pathlib import Path
import subprocess
import tempfile

KEYS = tuple(prefix + "UCSORG" + direction
             for prefix in ("", "P")
             for direction in ("TOP", "BOTTOM", "LEFT", "RIGHT", "FRONT", "BACK"))
VERSIONS = (("AC1015", 2000), ("AC1018", 2004), ("AC1021", 2007),
            ("AC1024", 2010), ("AC1027", 2013), ("AC1032", 2018))
SIGNATURE = b"AutoCAD Binary DXF\r\n\x1a\0"
AXES = False


def value(profile, index):
    if AXES:
        role = index % 3
        if role == 0:
            if profile == 2:
                return (0.0, 0.0, 0.0)
            n = index + 1 + 20 * profile
            return (n + 0.25, -n - 0.5, n + 0.75)
        if profile == 2:
            return (1, 0, 0) if role == 1 else (0, 1, 0)
        if (profile + index // 3) % 2 == 0:
            return (0, 1, 0) if role == 1 else (-1, 0, 0)
        return (0, 0, 1) if role == 1 else (1, 0, 0)
    if profile == 2:
        return (0.0, 0.0, 0.0)
    n = index + 1 + 20 * profile
    return (n + 0.25, -n - 0.5, n + 0.75)


def expected(profile):
    return {key: value(profile, i) for i, key in enumerate(KEYS)}


def run(*args):
    if AXES and len(args) > 1 and args[1] in ("--write", "--read", "--dxf"):
        args = (args[0], "--axes-" + args[1][2:], *args[2:])
    return subprocess.run(args, check=True, capture_output=True, text=True, timeout=180).stdout


def report(text, wanted):
    actual = {key: tuple(map(float, val.split(",")))
              for key, val in (line.split("=", 1) for line in text.splitlines())}
    if actual != wanted:
        raise AssertionError(("libdxfrw", actual, wanted))


def check_dwg(codec, dwgread, oda, root):
    generated = root / "generated"
    generated.mkdir()
    run(codec, "--write", str(generated))

    def check(path, version, wanted):
        if path.read_bytes()[:6] != version.encode("ascii"):
            raise AssertionError((path, "wrong DWG version"))
        header = json.loads(run(dwgread, "-O", "JSON", str(path)))["HEADER"]
        actual = {key: tuple(header.get(key, ())) for key in KEYS}
        if actual != wanted:
            raise AssertionError(("LibreDWG", path, actual, wanted))
        report(run(codec, "--read", str(path)), wanted)

    for version, year in VERSIONS:
        source, target = (root / (version + suffix) for suffix in ("-in", "-out"))
        source.mkdir()
        target.mkdir()
        for profile in range(3):
            name = f"{version}-{profile}.dwg"
            path = generated / name
            check(path, version, expected(profile))
            (source / name).write_bytes(path.read_bytes())
        run(oda, str(source), str(target), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
        for profile in range(3):
            path = target / f"{version}-{profile}.dwg"
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise AssertionError((path, "ODA rejected file"))
            check(path, version, expected(profile))
    print("18 generated DWGs and 18 ODA resaves passed")


def check_dxf(codec, root):
    import ezdxf
    from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    from ezdxf.sections.headervars import HEADER_VAR_MAP

    if ezdxf.__version__ != "1.4.4":
        raise AssertionError("requires ezdxf 1.4.4")
    source, output = (root / name for name in ("input.dxf", "output.dxf"))
    modes = ("ascii", "binary")

    def inspect(path, mode, version, wanted):
        data = path.read_bytes()
        if data.startswith(SIGNATURE) != (mode == "binary"):
            raise AssertionError("wrong DXF encoding")
        tags = binary_tags_loader(data) if mode == "binary" else ascii_tags_loader(StringIO(data.decode("ascii")))
        actual, current, actual_version = {}, None, None
        for code, val in tags:
            if code == 9:
                current = val
            elif current == "$ACADVER":
                if code != 1:
                    raise AssertionError("wrong version group")
                actual_version, current = val, None
            elif current and current.startswith("$") and current[1:] in KEYS:
                if code == 10:
                    if current[1:] in actual:
                        raise AssertionError(("duplicate point", current))
                    actual[current[1:]] = [float(val)]
                elif code in (20, 30):
                    actual[current[1:]].append(float(val))
                    if code == 30:
                        current = None
                else:
                    raise AssertionError(("wrong point group", current, code))
        actual = {key: tuple(point) for key, point in actual.items()}
        if actual_version != version or actual != wanted:
            raise AssertionError(("ezdxf", version, actual_version, actual, wanted))

    count = 0
    for version, _ in VERSIONS:
        for profile in range(3):
            wanted = expected(profile)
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
                    for key, point in wanted.items():
                        definition = HEADER_VAR_MAP["$" + key]
                        if definition.code != 10 or not definition.mindxf <= version <= definition.maxdxf:
                            raise AssertionError((key, version, definition))
                        writer.write_tag2(9, "$" + key)
                        for code, component in zip((10, 20, 30), point):
                            writer.write_tag2(code, component)
                    writer.write_tag2(0, "ENDSEC")
                    writer.write_tag2(0, "EOF")
                inspect(source, input_mode, version, wanted)
                for output_mode in modes:
                    report(run(codec, "--dxf", version, input_mode, output_mode, str(source), str(output)), wanted)
                    inspect(output, output_mode, version, wanted)
                    count += 1
    print(f"{count} independent DXF conversions passed")


def main():
    global AXES, KEYS
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--dxf", action="store_true")
    mode.add_argument("--dwg", action="store_true")
    parser.add_argument("--axes", action="store_true")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    if args.axes:
        AXES = True
        KEYS = tuple(prefix + key for prefix in ("", "P") for key in ("UCSORG", "UCSXDIR", "UCSYDIR"))
    if args.dwg and not (args.dwgread and args.oda):
        parser.error("--dwg requires --dwgread and --oda")
    with tempfile.TemporaryDirectory(prefix="orthographic-ucs-") as directory:
        if args.dxf:
            check_dxf(args.codec, Path(directory))
        else:
            check_dwg(args.codec, args.dwgread, args.oda, Path(directory))


if __name__ == "__main__":
    main()
