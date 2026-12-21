#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check INSERT child ownership in pinned LibreDWG source drawings."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

SAMPLES = {
    "2010/gh209_1.dwg": ("AC1024", "4d3d81a0dd7b7a845368e3517ad745b763a9e338b0bae09e78e86c5bf2742e27", 3),
    "2013/mlatt.dwg": ("AC1027", "71c159427198f5da5b5e0fb561bc116f987dbf0839f6d31ebc14a4baef4be942", 1),
    "2013/gh44-error.dwg": ("AC1027", "55017b3ec51409889179295d6d96ffd51ab8bc2b7204efc563411cd0ecb57a99", 1),
    "2018/pspace_attrib.dwg": ("AC1032", "0ac998480d8707767b44be28e82d77236175f9e0dad689442c5d4dffeb36a691", 1),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(root, dwgread):
    for name, (version, digest, count) in SAMPLES.items():
        path = root / name
        data = path.read_bytes()
        require(data[:6] == version.encode() and hashlib.sha256(data).hexdigest() == digest,
                f"{name}: version or SHA-256 differs")
        objects = json.loads(subprocess.check_output(
            [dwgread, "-O", "minJSON", str(path)], stderr=subprocess.PIPE, timeout=120))["OBJECTS"]
        by_handle = {o["handle"][-1]: o for o in objects if o.get("handle")}
        require(len(by_handle) == sum(bool(o.get("handle")) for o in objects),
                f"{name}: duplicate object handle")
        blocks = {}
        for block in objects:
            if block.get("object") != "BLOCK_HEADER":
                continue
            for handle in block.get("entities", []):
                blocks.setdefault(handle[-1], []).append(block["handle"][-1])
        inserts = [o for o in objects if o.get("entity") == "INSERT" and o.get("has_attribs")]
        require(len(inserts) == count, f"{name}: unexpected attributed INSERT count")
        for insert in inserts:
            handle = insert["handle"][-1]
            children = [h[-1] for h in insert["attribs"]] + [insert["seqend"][-1]]
            require(len(blocks.get(handle, [])) == 1 and len(set(children)) == len(children),
                    f"{name}: INSERT block membership or child handles differ")
            for child, kind in zip(children, ["ATTRIB"] * (len(children) - 1) + ["SEQEND"]):
                obj = by_handle[child]
                require(obj.get("entity") == kind and obj.get("ownerhandle", [0])[-1] == handle
                        and child not in blocks, f"{name}: {child:X} is not owned solely by INSERT {handle:X}")
        print(f"{name}: {count} attributed INSERTs have separate child ownership")


def check_polyline(objects, by_handle, year):
    polyline, = [o for o in objects if o.get("entity") == "POLYLINE_2D"]
    handle = polyline["handle"][-1]
    if year == 2000:
        first, last = polyline["first_vertex"][-1], polyline["last_vertex"][-1]
        vertices = list(range(first, last + 1))
    else:
        vertices = [h[-1] for h in polyline["vertex"]]
    require(len(vertices) == 3, f"{year}: polyline vertex count differs")
    for index, vertex in enumerate(vertices):
        obj = by_handle[vertex]
        require(obj["entity"] == "VERTEX_2D" and obj["ownerhandle"][-1] == handle
                and obj["point"] == [index + 2.0, index + 3.0, 0.0],
                f"{year}: polyline vertex {index} differs")
    end = by_handle[polyline["seqend"][-1]]
    require(end["entity"] == "SEQEND" and end["ownerhandle"][-1] == handle,
            f"{year}: polyline SEQEND owner differs")
    return polyline


def check_generated(writer, dwgread):
    versions = {2000: "AC1015", 2004: "AC1018", 2007: "AC1021", 2010: "AC1024",
                2013: "AC1027", 2018: "AC1032"}
    with tempfile.TemporaryDirectory(prefix="libdxfrw-compound-owner-") as temp:
        for year, version in versions.items():
            path = Path(temp) / f"{year}.dwg"
            subprocess.run([writer, str(path), str(year)], check=True, timeout=60)
            require(path.read_bytes()[:6] == version.encode(), f"{year}: wrong DWG version")
            objects = json.loads(subprocess.check_output(
                [dwgread, "-O", "minJSON", str(path)], stderr=subprocess.PIPE, timeout=120))["OBJECTS"]
            by_handle = {o["handle"][-1]: o for o in objects if o.get("handle")}
            require(len(by_handle) == sum(bool(o.get("handle")) for o in objects),
                    f"{year}: duplicate handle")
            blocks = [o for o in objects if o.get("object") == "BLOCK_HEADER"]
            model, = [o for o in blocks if o["name"] == "*Model_Space"]
            target, = [o for o in blocks if o["name"] == "COMPOUND_OWNER"]
            insert, = [o for o in objects if o.get("entity") == "INSERT"]
            line, = [o for o in objects if o.get("entity") == "LINE"]
            polyline = check_polyline(objects, by_handle, year) if year <= 2010 else None
            handle, line_handle = insert["handle"][-1], line["handle"][-1]
            polyline_handle = polyline["handle"][-1] if polyline else None
            require(insert["block_header"][-1] == target["handle"][-1]
                    and [h[-1] for h in target["inserts"]] == [handle],
                    f"{year}: INSERT target or reverse reference differs")
            if year == 2000:
                require(model["first_entity"][-1] == handle and model["last_entity"][-1] == line_handle
                        and insert["next_entity"][-1] == polyline_handle
                        and polyline["prev_entity"][-1] == handle
                        and polyline["next_entity"][-1] == line_handle
                        and line["prev_entity"][-1] == polyline_handle, f"{year}: block chain differs")
                attributes = [insert["first_attrib"][-1], insert["last_attrib"][-1]]
            else:
                expected = [handle] + ([polyline_handle] if polyline else []) + [line_handle]
                require([h[-1] for h in model["entities"]] == expected,
                        f"{year}: BLOCK_RECORD contains child entities or misses a parent")
                attributes = [h[-1] for h in insert["attribs"]]
            require(len(attributes) == 2 and len(set(attributes)) == 2, f"{year}: ATTRIB count differs")
            for child, tag, value in zip(attributes, ("FIRST", "SECOND"), ("one", "two")):
                obj = by_handle[child]
                require(obj["entity"] == "ATTRIB" and obj["ownerhandle"][-1] == handle
                        and obj["tag"] == tag and obj["text_value"] == value,
                        f"{year}: ATTRIB {child:X} differs")
            end = by_handle[insert["seqend"][-1]]
            require(end["entity"] == "SEQEND" and end["ownerhandle"][-1] == handle,
                    f"{year}: SEQEND owner differs")
            print(f"{year}: BLOCK_RECORD and INSERT ownership match")


def check_native(writer, dwgread, oda):
    with tempfile.TemporaryDirectory(prefix="libdxfrw-compound-native-") as temp:
        source, target = Path(temp) / "source", Path(temp) / "target"
        source.mkdir()
        target.mkdir()
        years = (2000, 2004, 2007, 2010, 2013, 2018)
        for year in years:
            subprocess.run([writer, str(source / f"{year}.dwg"), str(year)], check=True, timeout=60)
        subprocess.run([oda, str(source), str(target), "ACAD2018", "DWG", "0", "0", "*.dwg"],
                       check=True, capture_output=True, timeout=120)
        for year in years:
            path = target / f"{year}.dwg"
            require(path.read_bytes()[:6] == b"AC1032", f"{year}: native output version differs")
            objects = json.loads(subprocess.check_output(
                [dwgread, "-O", "minJSON", str(path)], stderr=subprocess.PIPE, timeout=120))["OBJECTS"]
            by_handle = {o["handle"][-1]: o for o in objects if o.get("handle")}
            model, = [o for o in objects if o.get("object") == "BLOCK_HEADER" and o["name"] == "*Model_Space"]
            insert, = [o for o in objects if o.get("entity") == "INSERT"]
            line, = [o for o in objects if o.get("entity") == "LINE"]
            polyline = check_polyline(objects, by_handle, 2018) if year <= 2010 else None
            handle = insert["handle"][-1]
            expected = [handle] + ([polyline["handle"][-1]] if polyline else []) + [line["handle"][-1]]
            require([h[-1] for h in model["entities"]] == expected,
                    f"{year}: native block membership differs")
            attributes = [by_handle[h[-1]] for h in insert["attribs"]]
            require(len(attributes) == 2 and [(a["tag"], a["text_value"]) for a in attributes]
                    == [("FIRST", "one"), ("SECOND", "two")]
                    and all(a["entity"] == "ATTRIB" and a["ownerhandle"][-1] == handle for a in attributes),
                    f"{year}: native attribute ownership differs")
            end = by_handle[insert["seqend"][-1]]
            require(end["entity"] == "SEQEND" and end["ownerhandle"][-1] == handle,
                    f"{year}: native SEQEND ownership differs")
            print(f"{year}: ODA resave retains BLOCK_RECORD and INSERT ownership")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--dir", type=Path)
    mode.add_argument("--writer")
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda")
    args = parser.parse_args()
    if args.oda:
        require(bool(args.writer), "--oda requires --writer")
        check_native(args.writer, args.dwgread, args.oda)
    elif args.writer:
        check_generated(args.writer, args.dwgread)
    else:
        check(args.dir, args.dwgread)


if __name__ == "__main__":
    main()
