#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check unit HEADER fields against ezdxf's versioned definitions and wire codecs."""
from io import StringIO
from pathlib import Path
import subprocess
import sys
import tempfile

import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
from ezdxf.sections.headervars import HEADER_VAR_MAP

KEYS = ("$LUNITS", "$LUPREC", "$AUNITS", "$AUPREC")
VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
SIGNATURE = b"AutoCAD Binary DXF\r\n\x1a\0"


def generate(path, version, mode, values):
    doc = ezdxf.new(version)
    for key, value in zip(KEYS, values):
        doc.header[key] = value
        definition = HEADER_VAR_MAP[key]
        if definition.code != 70 or not definition.mindxf <= version <= definition.maxdxf:
            raise AssertionError((key, version, definition))
    with path.open("wb" if mode == "binary" else "w", **(
            {} if mode == "binary" else {"encoding": "ascii"})) as stream:
        writer = (BinaryTagWriter if mode == "binary" else TagWriter)(stream, dxfversion=version)
        if mode == "binary":
            writer.write_signature()
        writer.write_tag2(0, "SECTION")
        writer.write_tag2(2, "HEADER")
        writer.write_tag2(9, "$ACADVER")
        writer.write_tag2(1, version)
        for key in KEYS:
            writer.write_tag2(9, key)
            writer.write_tag2(HEADER_VAR_MAP[key].code, doc.header[key])
        writer.write_tag2(0, "ENDSEC")
        writer.write_tag2(0, "EOF")


def inspect(path, mode, version):
    data = path.read_bytes()
    if data.startswith(SIGNATURE) != (mode == "binary"):
        raise AssertionError("wrong encoding")
    tags = binary_tags_loader(data) if mode == "binary" else ascii_tags_loader(StringIO(data.decode("ascii")))
    result, current, actual_version = {}, None, None
    for code, value in tags:
        if code == 9:
            current = value
        elif current == "$ACADVER":
            if code != 1:
                raise AssertionError((current, code))
            actual_version, current = value, None
        elif current in KEYS:
            if code != HEADER_VAR_MAP[current].code or current in result:
                raise AssertionError((current, code, value))
            result[current] = int(value)
            current = None
    if actual_version != version or set(result) != set(KEYS):
        raise AssertionError(result)
    return result


def main():
    global KEYS
    flags = len(sys.argv) == 3 and sys.argv[2] == "--flags"
    more = len(sys.argv) == 3 and sys.argv[2] == "--more-flags"
    if (len(sys.argv) != 2 and not (flags or more)) or ezdxf.__version__ != "1.4.4":
        raise SystemExit("requires ezdxf 1.4.4 and header test executable")
    if flags:
        KEYS = ("$ORTHOMODE", "$REGENMODE", "$FILLMODE", "$QTEXTMODE",
                "$MIRRTEXT", "$LIMCHECK", "$ATTMODE")
    if more:
        KEYS = ("$PLINEGEN", "$PSLTSCALE", "$USRTIMER", "$SKPOLY", "$ANGDIR",
                "$SPLFRAME", "$PLIMCHECK", "$VISRETAIN", "$DISPSILH")
    if more:
        profiles = ((0, 1, 0, 1, 0, 1, 0, 1, 0), (1, 0, 1, 0, 1, 0, 1, 0, 1),
                    (0, 0, 1, 1, 0, 0, 1, 1, 0))
    elif flags:
        profiles = ((0, 1, 0, 1, 0, 1, 0), (1, 0, 1, 0, 1, 0, 1),
                    (0, 0, 1, 1, 1, 0, 2), (1, 1, 0, 0, 0, 1, 2))
    else:
        profiles = ((2, 4, 0, 2), (1, 0, 1, 8), (3, 8, 2, 0), (4, 1, 3, 7),
                    (5, 7, 4, 1), (2, 2, 0, 6), (3, 3, 1, 5), (4, 5, 2, 4), (5, 6, 3, 3))
    with tempfile.TemporaryDirectory(prefix="header-units-") as directory:
        source, output = (Path(directory) / name for name in ("input.dxf", "output.dxf"))
        count = 0
        for version in VERSIONS:
            # Each legal value occurs at least once.
            for values in profiles:
                if len(values) != len(KEYS):
                    raise AssertionError("profile width does not match field count")
                expected = dict(zip(KEYS, values))
                for input_mode in ("ascii", "binary"):
                    generate(source, version, input_mode, values)
                    if inspect(source, input_mode, version) != expected:
                        raise AssertionError("producer changed values")
                    for output_mode in ("ascii", "binary"):
                        run = subprocess.run([sys.argv[1], "--convert-more-header" if more else "--convert-flag-header" if flags else "--convert-unit-header", version,
                                              input_mode, output_mode, source, output],
                                             check=True, capture_output=True, text=True)
                        decoded = dict(line.split("=", 1) for line in run.stdout.splitlines())
                        if decoded != {key: str(value) for key, value in expected.items()}:
                            raise AssertionError(("decode", version, input_mode, decoded))
                        if inspect(output, output_mode, version) != expected:
                            raise AssertionError(("encode", version, output_mode))
                        count += 1
        print(f"{count} independent HEADER conversions passed")


if __name__ == "__main__":
    main()
