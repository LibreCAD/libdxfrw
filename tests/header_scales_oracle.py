#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check scalar HEADER projections against ezdxf or LibreDWG and ODA."""
import argparse
from io import StringIO
import json
from pathlib import Path
import subprocess
import tempfile

KEYS = (
    'LTSCALE', 'CMLSCALE', 'CELTSCALE', 'DIMSCALE', 'DIMASZ',
    'DIMEXO', 'DIMDLI', 'DIMRND', 'DIMEXE', 'DIMDLE',
    'DIMTP', 'DIMTM', 'DIMTXT', 'DIMCEN', 'DIMTSZ',
    'DIMLFAC', 'DIMTVP', 'DIMTFAC', 'DIMGAP', 'DIMALTF',
    'PDSIZE', 'PLINEWID', 'THICKNESS', 'TRACEWID', 'SKETCHINC',
    'FILLETRAD', 'CHAMFERA', 'CHAMFERB', 'CHAMFERC', 'CHAMFERD',
    'ELEVATION', 'PELEVATION', 'DIMALTRND', 'PSVPSCALE'
)
VERSIONS = (("AC1015", 2000), ("AC1018", 2004), ("AC1021", 2007),
            ("AC1024", 2010), ("AC1027", 2013), ("AC1032", 2018))
VALUES = (
    (
        1.25, 2.5, 0.75, 3.5, 0.125,
        0.25, 1.5, 0.375, 0.625, 0.25,
        0.5, 0.75, 1.125, -0.25, 0.125,
        2.5, 0.25, 0.75, 0.125, 3.5,
        0.125, 0.25, -0.5, 1.5, 0.75,
        2.25, 0.5, 0.75, 1.25, 1.75,
        -2.5, 3.5, 0.375, 1.25
    ),
    (
        4.5, 0.5, 2.25, 1.25, 2.75,
        0.625, 0.875, 0.0, 1.5, 0.5,
        0.25, 0.125, 2.25, 0.5, 0.0,
        0.5, -0.5, 1.5, 0.375, 2.25,
        2.0, 1.25, 0.5, 2.75, 1.5,
        0.125, 1.5, 0.25, 0.75, 2.5,
        4.25, -1.5, 0.625, 4.5
    ),
    (
        1.0, 20.0, 1.0, 1.0, 0.18,
        0.0625, 0.38, 0.5, 0.18, 0.0,
        0.0, 0.0, 0.18, 0.09, 0.0,
        1.0, 0.0, 1.0, 0.09, 25.4,
        0.0, 0.0, 0.0, 1.0, 1.0,
        0.0, 0.0, 0.0, 0.0, 0.0,
        0.0, 0.0, 0.0, 1.0
    )
)
SIGNATURE = b"AutoCAD Binary DXF\r\n\x1a\0"


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True, timeout=120).stdout


def report(output, expected):
    actual = dict(line.split("=", 1) for line in output.splitlines())
    if {key: float(value) for key, value in actual.items()} != expected:
        raise AssertionError(("libdxfrw", actual, expected))


def check_dxf(codec, root):
    import ezdxf
    from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    from ezdxf.sections.headervars import HEADER_VAR_MAP

    if ezdxf.__version__ != "1.4.4":
        raise AssertionError("requires ezdxf 1.4.4")
    source, output = (root / name for name in ("input.dxf", "output.dxf"))
    modes = ("ascii", "binary")

    def inspect(path, mode, version, expected):
        data = path.read_bytes()
        if data.startswith(SIGNATURE) != (mode == "binary"):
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
            elif current and current.startswith("$") and current[1:] in KEYS:
                if code != 40 or current[1:] in actual:
                    raise AssertionError(("wrong or duplicate group", current, code))
                actual[current[1:]] = float(value)
                current = None
        if actual_version != version or actual != expected:
            raise AssertionError(("ezdxf", version, actual_version, actual, expected))

    count = 0
    for version, _ in VERSIONS:
        for values in VALUES:
            expected = dict(zip(KEYS, values))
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
                    report(run(codec, "--dxf", version, input_mode, output_mode, str(source), str(output)), expected)
                    inspect(output, output_mode, version, expected)
                    count += 1
    print(f"{count} independent DXF conversions passed")


def check_dwg(codec, dwgread, oda, root):
    incoming = root / "generated"
    incoming.mkdir()
    run(codec, "--write", str(incoming))

    def check(path, version, expected):
        if path.read_bytes()[:6] != version.encode("ascii"):
            raise AssertionError((path, "wrong DWG version"))
        native = json.loads(run(dwgread, "-O", "JSON", str(path)))["HEADER"]
        actual = {key: native.get(key) for key in KEYS}
        if actual != expected:
            raise AssertionError(("LibreDWG", path, actual, expected))
        report(run(codec, "--read", str(path)), expected)

    for version, year in VERSIONS:
        source, target = (root / (version + suffix) for suffix in ("-in", "-out"))
        source.mkdir()
        target.mkdir()
        for index, values in enumerate(VALUES):
            name = f"{version}-{index}.dwg"
            path = incoming / name
            check(path, version, dict(zip(KEYS, values)))
            (source / name).write_bytes(path.read_bytes())
        run(oda, str(source), str(target), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
        for index, values in enumerate(VALUES):
            path = target / f"{version}-{index}.dwg"
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise AssertionError((path, "ODA rejected file"))
            check(path, version, dict(zip(KEYS, values)))
    print("18 generated DWGs and 18 ODA resaves passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("dxf", "dwg"))
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    if args.mode == "dwg" and not (args.dwgread and args.oda):
        parser.error("dwg mode requires --dwgread and --oda")
    with tempfile.TemporaryDirectory(prefix="header-scales-") as directory:
        root = Path(directory)
        if args.mode == "dxf":
            check_dxf(args.codec, root)
        else:
            check_dwg(args.codec, args.dwgread, args.oda, root)


if __name__ == "__main__":
    main()
