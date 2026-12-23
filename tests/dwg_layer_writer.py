#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check generated layer fields in six DWG versions and optional LibreDWG."""
import argparse
import json
import shutil
from pathlib import Path
import subprocess
import tempfile

from dwg_layer_witness import capture, compare, handle, reference

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
EXPECTED = {
    "0": (0, 7, -1, 0xC3, 1, 31),
    "WitnessDefault": (0, 7, -1, 0xC3, 1, 31),
    "WitnessExplicit": (7, 5, -1, 0xC3, 0, 7),
}


def check_fields(rows, path, version):
    expected = dict(EXPECTED)
    if version != "AC1015":
        expected["WitnessRgb"] = (0, 256, 0x123456, 0xC2, 1, 31)
    names = {}
    for name, flags, color, rgb, method, plot, weight, owner, xref, ltype, style, material in rows.values():
        if name in names or not owner or xref or not ltype or style or material:
            raise ValueError(f"{path}: invalid layer links for {name}")
        names[name] = (flags & 7, color, rgb, method, plot, weight)
    if names != expected:
        raise ValueError(f"{path}: layer fields {names!r} != {expected!r}")


def check_ltype(writer, path, version, dwgread, resaved=False):
    output = subprocess.run([writer, "--read-ltype", str(path)], check=True,
                            capture_output=True, text=True, timeout=60).stdout
    fields = output.strip().split("\t")
    if len(fields) != 10:
        raise ValueError(f"{path}: malformed LTYPE callback {fields!r}")
    record, owner = map(int, fields[:2])
    flags, count = map(int, fields[4:6])
    length, alignment, *dashes = map(float, fields[6:])
    expected_flags = 0 if version in ("AC1015", "AC1018") and not resaved else 64
    if (not record or not owner or fields[2:4] != ["WitnessDash", "Dash 10 gap 5"]
            or (flags, count, length, alignment, dashes)
            != (expected_flags, 2, 15.0, 65.0, [10.0, -5.0])):
        raise ValueError(f"{path}: unexpected LTYPE callback {fields!r}")
    if not dwgread:
        return
    result = subprocess.run([dwgread, "-O", "JSON", str(path)], check=True,
                            capture_output=True, timeout=60)
    objects = json.loads(result.stdout)["OBJECTS"]
    controls = [o for o in objects if o.get("object") == "LTYPE_CONTROL"]
    records = [o for o in objects if o.get("object") == "LTYPE"
               and o.get("name") == "WitnessDash"]
    layers = [o for o in objects if o.get("object") == "LAYER"
              and o.get("name") == "WitnessExplicit"]
    if len(controls) != 1 or len(records) != 1 or len(layers) != 1:
        raise ValueError(f"{path}: LTYPE graph cardinality differs")
    control, reference_record, layer = controls[0], records[0], layers[0]
    if (handle(reference_record["handle"]) != record
            or reference_record["ownerhandle"][0] != 4
            or handle(reference_record["ownerhandle"]) != owner
            or handle(control["handle"]) != owner
            or not any(e[0] == 2 and handle(e) == record for e in control["entries"])
            or layer["ltype"][0] != 5 or handle(layer["ltype"]) != record
            or reference_record["description"] != fields[3]
            or reference_record["pattern_len"] != length
            or reference_record["alignment"] != alignment
            or reference_record["numdashes"] != count):
        raise ValueError(f"{path}: independent LTYPE fields or links differ")
    elements = reference_record["dashes"]
    if (reference_record["xref"][0] != 5
            or (version != "AC1015" and not reference_record["is_xdic_missing"])):
        raise ValueError(f"{path}: invalid LTYPE null reference roles")
    if ([e["length"] for e in elements] != dashes
            or any(e["complex_shapecode"] or e["shape_flag"] or e["style"][0] != 5
                   or handle(e["style"])
                   or e["x_offset"] or e["y_offset"] or e["scale"] not in
                   ((0.0, 1.0) if resaved else (1.0,))
                   or e["rotation"] for e in elements)):
        raise ValueError(f"{path}: independent LTYPE elements differ")


def dxf_pairs(path):
    lines = path.read_text(encoding="ascii").splitlines()
    if len(lines) % 2:
        raise ValueError(f"{path}: incomplete DXF tag")
    return [(int(lines[i]), lines[i + 1].strip()) for i in range(0, len(lines), 2)]


def dxf_ltype_record(path):
    pairs = dxf_pairs(path)
    records = []
    for index, pair in enumerate(pairs):
        if pair != (0, "LTYPE"):
            continue
        end = index + 1
        while end < len(pairs) and pairs[end][0] != 0:
            end += 1
        record = pairs[index + 1:end]
        if (2, "WitnessDash") in record:
            records.append(record)
    if len(records) != 1:
        raise ValueError(f"{path}: expected one WitnessDash DXF record")
    record = records[0]
    values = lambda code: [value for tag, value in record if tag == code]
    if (len(values(5)) != 1 or not int(values(5)[0], 16) or values(330) != ["5"]
            or values(2) != ["WitnessDash"] or values(3) != ["Dash 10 gap 5"]
            or list(map(int, values(72))) != [65]
            or list(map(int, values(73))) != [2]
            or list(map(float, values(40))) != [15.0]
            or list(map(float, values(49))) != [10.0, -5.0]
            or list(map(int, values(74))) != [0, 0]):
        raise ValueError(f"{path}: DXF LTYPE tags differ: {record!r}")


def check_dxf_ltype(writer, directory, version):
    output = directory / (version + "-written.dxf")
    subprocess.run([writer, "--write-dxf", str(output), version], check=True, timeout=60)
    dxf_ltype_record(output)
    # Independently assembled DXF tags exercise the reader without using its writer.
    tags = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, version),
            (0, "ENDSEC"), (0, "SECTION"), (2, "TABLES"),
            (0, "TABLE"), (2, "LTYPE"), (5, "5"), (330, "0"),
            (100, "AcDbSymbolTable"), (70, "1"),
            (0, "LTYPE"), (5, "31"), (330, "5"),
            (100, "AcDbSymbolTableRecord"), (100, "AcDbLinetypeTableRecord"),
            (2, "WitnessDash"), (70, "0"), (3, "Dash 10 gap 5"),
            (72, "65"), (73, "2"), (40, "15"),
            (49, "10"), (74, "0"), (49, "-5"), (74, "0"),
            (0, "ENDTAB"), (0, "ENDSEC"), (0, "EOF")]
    source = directory / (version + "-source.dxf")
    source.write_text("".join(f"{code:3d}\n{value}\n" for code, value in tags),
                      encoding="ascii")
    result = subprocess.run([writer, "--read-dxf", str(source)], check=True,
                            capture_output=True, text=True, timeout=60)
    fields = result.stdout.strip().split("\t")
    if (len(fields) != 10 or fields[:2] != ["49", "5"]
            or fields[2:4] != ["WitnessDash", "Dash 10 gap 5"]
            or list(map(float, fields[5:])) != [2, 15, 65, 10, -5]):
        raise ValueError(f"{source}: unexpected DXF LTYPE callback {fields!r}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda", help="ODA File Converter for independent same-version resaves")
    args = parser.parse_args()
    if args.oda and not args.dwgread:
        parser.error("--oda requires --dwgread")
    with tempfile.TemporaryDirectory(prefix="libdxfrw-layer-") as directory:
        subprocess.run([args.writer, directory], check=True, timeout=60)
        for version in VERSIONS:
            path = Path(directory) / (version + ".dwg")
            with path.open("rb") as stream:
                if stream.read(6) != version.encode("ascii"):
                    raise ValueError(f"{path}: wrong version")
            check_dxf_ltype(args.writer, Path(directory), version)
            check_ltype(args.writer, path, version, args.dwgread)
            actual = capture(args.reader, path)
            check_fields(actual, path, version)
            if args.dwgread:
                compare(actual, reference(path, args.dwgread, generated_graph=True), len(actual), path)
            if args.oda:
                incoming = Path(directory) / (version + "-in")
                outgoing = Path(directory) / (version + "-out")
                incoming.mkdir()
                outgoing.mkdir()
                shutil.copyfile(path, incoming / path.name)
                year = {"AC1015": 2000, "AC1018": 2004, "AC1021": 2007,
                        "AC1024": 2010, "AC1027": 2013, "AC1032": 2018}[version]
                subprocess.run([args.oda, str(incoming), str(outgoing), f"ACAD{year}",
                                "DWG", "0", "1", "*.dwg"], check=True,
                               capture_output=True, timeout=180)
                diagnostics = "".join(p.read_text(errors="replace")
                                      for p in outgoing.glob("*.err"))
                if "AcDbLinetypeTableRecord" in diagnostics:
                    raise ValueError(f"{version}: ODA reported an LTYPE record error")
                resaved = outgoing / path.name
                if not resaved.is_file() or resaved.read_bytes()[:6] != version.encode("ascii"):
                    raise ValueError(f"{version}: ODA did not resave the drawing")
                check_ltype(args.writer, resaved, version, args.dwgread, resaved=True)
    print("Six versions: DXF and DWG LTYPE, layer links and indexed/RGB layer fields match"
          + (" LibreDWG" if args.dwgread else ""))


if __name__ == "__main__":
    main()
