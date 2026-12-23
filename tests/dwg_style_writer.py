#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded STYLE fields and ownership with independent DWG readback."""
import argparse
import json
import math
from pathlib import Path
import shutil
import subprocess
import tempfile

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
YEARS = (2000, 2004, 2007, 2010, 2013, 2018)


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, timeout=120).stdout


def callbacks(probe, kind, path):
    result = {}
    for line in run(probe, "--read-" + kind, str(path)).decode().splitlines():
        name, handle, owner, flags, height, width, angle, generation, last, font, big, xref = line.split("\t")
        assert name not in result and int(handle) and int(owner) == 3 and not int(xref)
        result[name] = (int(handle), int(flags) & 5, float(height), float(width),
                        float(angle), int(generation), float(last), font, big)
    return result


def expected(rows):
    assert set(rows) == {"WitnessDefault", "WitnessStyle"}
    assert rows["WitnessDefault"][1:] == (0, 0., 1., 0., 0, 1., "txt", "")
    assert rows["WitnessStyle"][1:] == (4, 2.5, .75, 12., 2, 3.5, "simplex.shx", "bigfont.shx")


def check_dwg(probe, path, reader):
    rows = callbacks(probe, "dwg", path)
    expected(rows)
    if not reader:
        return
    objects = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    control, = [obj for obj in objects if obj.get("object") == "STYLE_CONTROL"]
    entries = control["entries"]
    styles = {obj["name"]: obj for obj in objects if obj.get("object") == "STYLE"}
    def target(ref):
        return ref[-1] if len(ref) == 4 else ref[2]
    for name, values in rows.items():
        handle, flags, height, width, angle, gen, last, font, big = values
        obj = styles[name]
        assert target(obj["handle"]) == handle
        assert obj["ownerhandle"][0] == 4 and target(obj["ownerhandle"]) == target(control["handle"])
        assert any(e[0] == 2 and target(e) == handle for e in entries)
        assert obj["xref"][0] == 5 and not target(obj["xref"])
        assert not obj["is_shape"] and bool(obj["is_vertical"]) == bool(flags & 4)
        assert (obj["text_size"], obj["width_factor"], obj["generation"],
                obj["last_height"], obj["font_file"], obj["bigfont_file"]) == (
                    height, width, gen, last, font, big)
        assert math.isclose(obj["oblique_angle"], math.radians(angle), abs_tol=1e-12)


def check_dxf(probe, directory, version):
    path = directory / (version + ".dxf")
    run(probe, "--write-dxf", str(path), version)
    rows = callbacks(probe, "dxf", path)
    expected(rows)
    lines = path.read_text(encoding="ascii").splitlines()
    assert len(lines) % 2 == 0
    pairs = [(int(lines[i]), lines[i+1].strip()) for i in range(0, len(lines), 2)]
    records = {}
    for i, pair in enumerate(pairs):
        if pair != (0, "STYLE"):
            continue
        end = i + 1
        while end < len(pairs) and pairs[end][0] != 0:
            end += 1
        tags = dict(pairs[i+1:end])
        records[tags[2]] = tags
    for name, row in rows.items():
        tags = records[name]
        _, flags, height, width, angle, gen, last, font, big = row
        assert int(tags[5], 16) == row[0] and tags[330] == "3"
        assert (int(tags[70]) & 5, float(tags[40]), float(tags[41]), float(tags[50]),
                int(tags[71]), float(tags[42]), tags[3], tags[4]) == (
                    flags, height, width, angle, gen, last, font, big)
    # Independent DXF input exercises the reader without using the writer.
    tags = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, version),
            (0, "ENDSEC"), (0, "SECTION"), (2, "TABLES"),
            (0, "TABLE"), (2, "STYLE"), (5, "3"), (330, "0"),
            (100, "AcDbSymbolTable"), (70, "1"), (0, "STYLE"),
            (5, "31"), (330, "3"), (100, "AcDbSymbolTableRecord"),
            (100, "AcDbTextStyleTableRecord"), (2, "WitnessStyle"),
            (70, "4"), (40, "2.5"), (41, "0.75"), (50, "12"),
            (71, "2"), (42, "3.5"), (3, "simplex.shx"), (4, "bigfont.shx"),
            (0, "ENDTAB"), (0, "ENDSEC"), (0, "EOF")]
    source = directory / (version + "-source.dxf")
    source.write_text("".join(f"{code:3d}\n{value}\n" for code, value in tags), encoding="ascii")
    assert callbacks(probe, "dxf", source)["WitnessStyle"] == (
        0x31, 4, 2.5, .75, 12., 2, 3.5, "simplex.shx", "bigfont.shx")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    if args.oda and not args.dwgread:
        parser.error("--oda requires --dwgread")
    with tempfile.TemporaryDirectory(prefix="libdxfrw-style-") as temp:
        root = Path(temp)
        for version, year in zip(VERSIONS, YEARS):
            check_dxf(args.probe, root, version)
            path = root / (version + ".dwg")
            run(args.probe, "--write-dwg", str(path), version)
            assert path.read_bytes()[:6] == version.encode()
            check_dwg(args.probe, path, args.dwgread)
            if args.oda:
                incoming, outgoing = root / (version + "-in"), root / (version + "-out")
                incoming.mkdir()
                outgoing.mkdir()
                shutil.copyfile(path, incoming / path.name)
                run(args.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
                for error in outgoing.glob("*.err"):
                    assert "AcDbTextStyleTableRecord" not in error.read_text(errors="replace")
                check_dwg(args.probe, outgoing / path.name, args.dwgread)
    print("Six STYLE versions: DXF tags, callbacks, DWG fields and ownership match")


if __name__ == "__main__":
    main()
