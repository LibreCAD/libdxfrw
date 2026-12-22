#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check native ODA resaves of basic DWG geometry with LibreDWG."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from dwg_basic_geometry_witness import compare, libredwg_geometry
from dwg_basic_geometry_writer import (COUNTS, EXPECTED, VERSIONS, check_basic_graph,
                                       check_legacy_links, check_named_geometry, check_named_graph)


def check_owners(reader, path, profile):
    objects = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    records = [o for o in objects if o.get("entity") == "LINE"]
    blocks = [o for o in objects if o.get("object") == "BLOCK_HEADER"]
    lines = {o["handle"][-1]: o for o in records}
    members = {h: o["start"][0] for h, o in lines.items()}
    expected = {"*Model_Space": [1], "*Paper_Space": []}
    if profile == "reverse":
        expected["*Model_Space"] = [1, 2]
    if profile == "insert":
        insert, = [o for o in objects if o.get("entity") == "INSERT"]
        target, = [o for o in blocks if o["name"] == "BOUNDARY"]
        if insert["block_header"][-1] != target["handle"][-1] or insert["ins_pt"] != [7, 8, 0]:
            raise ValueError("INSERT target or position changed")
        members[insert["handle"][-1]] = "INSERT"
        expected = {"*Model_Space": ["INSERT"], "*Paper_Space": [], "BOUNDARY": [5]}
    if profile in ("attrib", "polyline"):
        prior, = [o for o in blocks if o["name"] == ("BOUNDARY" if profile == "attrib" else "*Paper_Space")]
        model, = [o for o in blocks if o["name"] == "*Model_Space"]
        kind = "INSERT" if profile == "attrib" else "POLYLINE_2D"
        parent, = [o for o in objects if o.get("entity") == kind]
        line, = records
        if ([h[-1] for h in prior["entities"]] != [line["handle"][-1]]
                or [h[-1] for h in model["entities"]] != [parent["handle"][-1]]):
            raise ValueError(f"{profile} crossed the previous owner boundary")
        return
    owners = {o["name"]: [members[h[-1]] for h in o.get("entities", [])] for o in blocks}
    if profile in ("mixed", "auto"):
        expected = {"*Model_Space": [1, 2], "*Paper_Space": [3, 4], "BOUNDARY": [5]}
    if profile == "auto":
        expected["OTHER"] = [6]
    if (owners != expected or len(blocks) != len(owners) or len(records) != len(lines)
            or len(members) != sum(map(len, expected.values()))
            or any(o["start"][1:] != [2, 3] or o["end"] != [4, 5, 6] for o in lines.values())):
        raise ValueError(f"{profile} owner or geometry mismatch: {owners}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda-converter", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        incoming, outgoing = (Path(directory) / name for name in ("input", "output"))
        incoming.mkdir()
        outgoing.mkdir()
        subprocess.run([args.writer, str(incoming)], check=True, timeout=90)
        (incoming / "AC1015.dwg").rename(incoming / "default.dwg")
        subprocess.run([args.writer, str(incoming), "--legacy-boundaries"], check=True, timeout=90)
        subprocess.run([args.writer, str(incoming), "--legacy-chain"], check=True, timeout=90)
        subprocess.run([args.oda_converter, str(incoming), str(outgoing), "ACAD2018",
                        "DWG", "0", "0", "*.dwg"], check=True, timeout=180,
                       capture_output=True)
        legacy = Path(directory) / "legacy"
        subset = Path(directory) / "subset"
        legacy.mkdir()
        subset.mkdir()
        for name in ("custom.dwg", "chain.dwg"):
            shutil.copyfile(incoming / name, subset / name)
            check_legacy_links(args.dwgread, outgoing / name)
        subprocess.run([args.oda_converter, str(subset), str(legacy), "ACAD2000",
                        "DWG", "0", "0", "*.dwg"], check=True, timeout=90, capture_output=True)
        named_in, named_out = (Path(directory) / name for name in ("named-in", "named-out"))
        named_in.mkdir()
        named_out.mkdir()
        subprocess.run([args.writer, str(named_in), "--modern-graph"], check=True, timeout=90)
        subprocess.run([args.oda_converter, str(named_in), str(named_out), "ACAD2018",
                        "DWG", "0", "0", "*.dwg"], check=True, timeout=180, capture_output=True)
        for version in VERSIONS[1:]:
            source, result = (folder / (version + ".dwg") for folder in (named_in, named_out))
            if not result.is_file() or result.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected named graph {version}")
            if check_named_graph(args.dwgread, source) != check_named_graph(args.dwgread, result):
                raise ValueError(f"ODA changed named graph identities for {version}")
            check_named_geometry(args.dwgread, result)
        for name in ("custom.dwg", "chain.dwg"):
            check_legacy_links(args.dwgread, legacy / name)
        for version in (*VERSIONS, "default", "single", "mixed", "auto", "retry", "seed", "object",
                        "reverse", "insert", "attrib", "polyline"):
            path = outgoing / (version + ".dwg")
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected {version}")
            if version in VERSIONS or version == "default":
                compare(libredwg_geometry(args.dwgread, path), EXPECTED,
                        version + " ODA resave", COUNTS)
                source = check_basic_graph(args.dwgread, incoming / (version + ".dwg"),
                                           legacy=version in ("AC1015", "default"),
                                           planned=version == "AC1015")
                if check_basic_graph(args.dwgread, path) != source:
                    raise ValueError(f"{version} ODA resave changed entity or layer identities")
            else:
                check_owners(args.dwgread, path, version)
                print(version, "ODA owner boundary matches")
                continue
            print(version, "ODA geometry matches")


if __name__ == "__main__":
    main()
