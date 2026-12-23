#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify bounded DIMENSION geometry and hard-pointer roles."""
import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, ref, run


def expected(kind):
    rows = []
    for i in range(3):
        n = i + 1
        row = {"style": "STANDARD" if i == 2 else "DIM_CUSTOM", "text": f"DIM {n}",
               "def": [10*n, 5*n, 0], "mid": [5*n, 5*n, 0]}
        if kind in ("radial", "diametric"):
            row.update(chord=[20*n, 5*n, 0], leader=n + 0.5)
        else:
            row.update(first=[0, 0, 0], second=[10*n, 0, 0])
        rows.append(row)
    return rows


def inspect(reader, codec, path, version, resaved, kind):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    read_mode = "--read-" + ("dwg" if kind == "linear" else kind)
    actual = [json.loads(line) for line in run(codec, read_mode, str(path)).splitlines()]
    if actual != expected(kind):
        raise AssertionError(("callbacks", path, actual, expected(kind)))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    styles = {r["name"].upper(): ref(r["handle"]) for r in records if r.get("object") == "DIMSTYLE"}
    blocks = {ref(r["handle"]): r for r in records if r.get("object") == "BLOCK_HEADER"}
    entity_type = {"linear": "DIMENSION_LINEAR", "aligned": "DIMENSION_ALIGNED",
                   "radial": "DIMENSION_RADIUS", "diametric": "DIMENSION_DIAMETER"}[kind]
    entities = [r for r in records if r.get("entity") == entity_type]
    ids = [ref(r["handle"]) for r in entities]
    if len(ids) != 3 or len(set(ids)) != 3:
        raise AssertionError(("dimensions", path, ids))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("endpoints", path))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("membership", path))
    used_blocks = set()
    for r, e in zip(entities, expected(kind)):
        block = r["block"]
        geometry_ok = ((r["first_arc_pt"] == e["chord"] and r["leader_len"] == e["leader"])
                       if kind in ("radial", "diametric") else
                       (r["xline1_pt"] == e["first"] and r["xline2_pt"] == e["second"]))
        if (r.get("entmode") != 2 or ref(r["dimstyle"]) != styles.get(e["style"])
                or r["user_text"] != e["text"] or r["def_pt"] != e["def"]
                or [*r["text_midpt"], r["elevation"]] != e["mid"]
                or not geometry_ok
                or r["extrusion"] != [0, 0, 1] or block[0] != 5
                or (kind == "linear" and (r["oblique_angle"] != 0 or r["dim_rotation"] != 0))):
            raise AssertionError(("fields", path, r, e))
        if resaved:
            target = blocks.get(ref(block))
            if (target is None or not target["name"].upper().startswith("*D")
                    or ref(block) in used_blocks):
                raise AssertionError(("anonymous block", path, block))
            used_blocks.add(ref(block))
        elif ref(block) != 0:
            raise AssertionError(("expected null block", path, block))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda", required=True)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--aligned", action="store_true")
    group.add_argument("--kind", choices=("linear", "aligned", "radial", "diametric"), default="linear")
    args = parser.parse_args()
    kind = "aligned" if args.aligned else args.kind
    mode = "dwg" if kind == "linear" else kind
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        generated = root / "generated"
        generated.mkdir()
        run(args.codec, "--write-" + mode, str(generated))
        for version, year in VERSIONS:
            source = generated / (version + ".dwg")
            inspect(args.dwgread, args.codec, source, version, False, kind)
            replay = root / (version + "-replay.dwg")
            run(args.codec, "--replay-" + mode, version, str(source), str(replay))
            inspect(args.dwgread, args.codec, replay, version, False, kind)
            incoming, outgoing = root / (version + "-in"), root / (version + "-out")
            incoming.mkdir()
            outgoing.mkdir()
            (incoming / source.name).write_bytes(source.read_bytes())
            run(args.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
            result = outgoing / source.name
            if not result.is_file() or result.with_suffix(".dwg.err").exists():
                raise AssertionError(("ODA refused", version))
            inspect(args.dwgread, args.codec, result, version, True, kind)
    print(f"6 {kind} dimension DWGs, 6 remapped replays and 6 ODA resaves passed")


if __name__ == "__main__":
    main()
