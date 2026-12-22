#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Create ODA AC1027 and AC1032 HELIX-in-block controls and check it independently.

The input is derived only from the repository's locally authored HELIX DXF.
ODA and LibreDWG are optional external test tools; no output is installed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def checked(command):
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=180, check=False)
    if result.returncode:
        raise RuntimeError(f"command failed ({result.returncode}): {command}\n{result.stdout}")
    return result.stdout


def make_block_source(source, destination):
    lines = source.read_text(encoding="utf-8").splitlines()
    if len(lines) % 2:
        raise ValueError("odd DXF group/value count")
    pairs = [(int(lines[i]), lines[i + 1]) for i in range(0, len(lines), 2)]

    def locate(sequence, start=0):
        for i in range(start, len(pairs) - len(sequence) + 1):
            if pairs[i:i + len(sequence)] == sequence:
                return i
        raise ValueError(f"missing unique fixture marker {sequence!r}")

    def record(name, handle, owner, subclass, extra):
        return [(0, name), (5, handle), (330, owner), (100, "AcDbEntity"),
                (8, "0"), (100, subclass), *extra]

    start = locate([(0, "HELIX")])
    end = next(i for i in range(start + 1, len(pairs)) if pairs[i][0] == 0)
    helix = pairs[start:end]
    del pairs[start:end]
    if helix[:3] != [(0, "HELIX"), (5, "22"), (330, "1")]:
        raise ValueError("fixture HELIX identity/owner changed")
    helix[2] = (330, "24")
    block_section = locate([(0, "SECTION"), (2, "BLOCKS")])
    block_end = locate([(0, "ENDSEC")], block_section)
    block = record("BLOCK", "25", "24", "AcDbBlockBegin", [
        (2, "HELIX_TEST"), (70, "0"), (10, "0.0"), (20, "0.0"),
        (30, "0.0"), (3, "HELIX_TEST"), (1, "")])
    block += helix + record("ENDBLK", "26", "24", "AcDbBlockEnd", [])
    pairs[block_end:block_end] = block
    table = locate([(0, "TABLE"), (2, "BLOCK_RECORD")])
    if pairs[table + 2] != (70, "2"):
        raise ValueError("fixture block-record count changed")
    pairs[table + 2] = (70, "3")
    table_end = locate([(0, "ENDTAB")], table)
    pairs[table_end:table_end] = [(0, "BLOCK_RECORD"), (5, "24"), (330, "0"),
        (100, "AcDbSymbolTableRecord"), (100, "AcDbBlockTableRecord"),
        (2, "HELIX_TEST"), (70, "0")]
    entities = locate([(0, "SECTION"), (2, "ENTITIES")])
    entities_end = locate([(0, "ENDSEC")], entities)
    pairs[entities_end:entities_end] = record("INSERT", "27", "1", "AcDbBlockReference", [
        (2, "HELIX_TEST"), (10, "0.0"), (20, "0.0"), (30, "0.0")])
    with destination.open("w", encoding="utf-8", newline="\n") as output:
        output.write("".join(f"{code:3d}\n{value}\n" for code, value in pairs))


def verify_dwgread(path, version):
    drawing = json.loads(path.read_text(encoding="utf-8"))
    if drawing["FILEHEADER"]["version"] != version:
        raise ValueError(f"expected {version}")
    rows = drawing["OBJECTS"]

    def one(key, value):
        matches = [row for row in rows if row.get(key) == value]
        if len(matches) != 1:
            raise ValueError(f"expected one {key}={value}, got {len(matches)}")
        return matches[0]

    def ident(row):
        return row["handle"][-1]

    def target(reference):
        return reference[-1]

    def once(references, handle):
        return sum(target(reference) == handle for reference in references) == 1

    blocks = [row for row in rows if row.get("object") == "BLOCK_HEADER"]
    named = [row for row in blocks if row.get("name") == "HELIX_TEST"]
    model = [row for row in blocks if row.get("name") == "*Model_Space"]
    if len(named) != 1 or len(model) != 1:
        raise ValueError("named/model block identity is not unique")
    named, model = named[0], model[0]
    helix, insert, spline = (one("entity", name) for name in ("HELIX", "INSERT", "SPLINE"))
    if (ident(named), ident(helix), ident(insert), ident(spline), ident(model)) != (0x24, 0x22, 0x27, 0x23, 1):
        raise ValueError("unexpected independent object identities")
    if (target(helix["ownerhandle"]) != ident(named) or len(named["entities"]) != 1
            or not once(named["entities"], ident(helix))
            or len(model["entities"]) != 2
            or not once(model["entities"], ident(insert))
            or not once(model["entities"], ident(spline))
            or target(insert["block_header"]) != ident(named)
            or len(named["inserts"]) != 1
            or not once(named["inserts"], ident(insert))):
        raise ValueError("independent block membership or INSERT relationship changed")
    if (helix["radius"], helix["turns"], helix["turn_height"], helix["handedness"],
            helix["constraint_type"]) != (1, 1, 4, 1, 2):
        raise ValueError("independent HELIX metadata changed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--oda", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--probe", required=True)
    parser.add_argument("--workdir", required=True, type=Path)
    args = parser.parse_args()
    args.workdir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="helix-block-", dir=args.workdir) as temporary:
        root = Path(temporary)
        source = root / "source"
        source.mkdir()
        make_block_source(args.source, source / "named.dxf")
        # The original modelspace HELIX is a negative control for the block check.
        (source / "model.dxf").write_bytes(args.source.read_bytes())
        for version,target in (("AC1027","ACAD2013"),("AC1032","ACAD2018")):
            output=root/version
            output.mkdir()
            checked([args.oda, str(source), str(output), target, "DWG", "0", "1", "*.dxf"])
            drawing, negative = output / "named.dwg", output / "model.dwg"
            observed = root / (version+"-dwgread.json")
            checked([args.dwgread, "-O", "JSON", "-o", str(observed), str(drawing)])
            verify_dwgread(observed,version)
            for label, path in (("source-dxf", source / "named.dxf"), ("oda-dwg", drawing),
                                ("modelspace-dwg", negative), ("libredwg-json", observed)):
                print(f"{version} {label} sha256={hashlib.sha256(path.read_bytes()).hexdigest()}")
            print(checked([args.probe, str(drawing)]).strip())
            print(checked([args.probe, str(negative), "--modelspace-control"]).strip())
            print(f"{version} LibreDWG verified named-block membership")


if __name__ == "__main__":
    main()
