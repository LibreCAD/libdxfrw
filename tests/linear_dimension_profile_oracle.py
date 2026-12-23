#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify bounded DIMENSION geometry and hard-pointer roles."""
import argparse
import json
import math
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
        elif kind == "angular":
            row.update(first=[0, 0, 0], second=[10*n, 0, 0], third=[0, 0, 0], arc=[15*n, 10*n, 0])
        elif kind == "angular3p":
            row.update(first=[10*n, 0, 0], second=[0, 10*n, 0], third=[0, 0, 0])
        elif kind == "ordinate":
            row.update(first=[20*n, 5*n, 0], second=[25*n, 10*n, 0], x_axis=int(i == 1))
        else:
            row.update(first=[0, 0, 0], second=[10*n, 0, 0])
        rows.append(row)
    return rows


def equivalent(a, b):
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(equivalent(a[k], b[k]) for k in a)
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(equivalent(x, y) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-12)
    return a == b


def inspect(reader, codec, path, version, resaved, kind):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    read_mode = "--read-" + ("dwg" if kind == "linear" else kind)
    actual = [json.loads(line) for line in run(codec, read_mode, str(path)).splitlines()]
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    styles = {r["name"].upper(): ref(r["handle"]) for r in records if r.get("object") == "DIMSTYLE"}
    blocks = {ref(r["handle"]): r for r in records if r.get("object") == "BLOCK_HEADER"}
    entity_type = {"linear": "DIMENSION_LINEAR", "aligned": "DIMENSION_ALIGNED",
                   "radial": "DIMENSION_RADIUS", "diametric": "DIMENSION_DIAMETER",
                   "angular": "DIMENSION_ANG2LN", "angular3p": "DIMENSION_ANG3PT",
                   "ordinate": "DIMENSION_ORDINATE"}[kind]
    entities = [r for r in records if r.get("entity") == entity_type]
    expected_rows = expected(kind)
    # ODA regenerates these placement points while rebuilding dimension blocks.
    # Check the regenerated values independently and retain exact checks on the
    # original and replayed files.
    normalized = {"angular": ("arc", "xline2end_pt"),
                  "angular3p": ("def", "def_pt"), "ordinate": ("second", "leader_endpt")}
    if resaved and kind in normalized:
        field, source = normalized[kind]
        for r, e in zip(entities, expected_rows):
            point = r[source]
            if len(point) != 3 or not all(math.isfinite(v) for v in point) or point[2] != 0:
                raise AssertionError(("normalized point", path, point))
            e[field] = point
    if not equivalent(actual, expected_rows):
        raise AssertionError(("callbacks", path, actual, expected_rows))
    ids = [ref(r["handle"]) for r in entities]
    if len(ids) != 3 or len(set(ids)) != 3:
        raise AssertionError(("dimensions", path, ids))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("endpoints", path))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("membership", path))
    used_blocks = set()
    for r, e in zip(entities, expected_rows):
        block = r["block"]
        if kind in ("radial", "diametric"):
            geometry_ok = r["first_arc_pt"] == e["chord"] and r["leader_len"] == e["leader"]
        elif kind == "angular":
            geometry_ok = (r["xline1start_pt"] == e["first"] and r["xline1end_pt"] == e["second"]
                           and r["xline2start_pt"] == e["third"] and r["xline2end_pt"] == e["arc"])
        elif kind == "angular3p":
            geometry_ok = (r["xline1_pt"] == e["first"] and r["xline2_pt"] == e["second"]
                           and r["center_pt"] == e["third"])
        elif kind == "ordinate":
            geometry_ok = (r["feature_location_pt"] == e["first"] and r["leader_endpt"] == e["second"]
                           and r["flag2"] == e["x_axis"])
        else:
            geometry_ok = r["xline1_pt"] == e["first"] and r["xline2_pt"] == e["second"]
        if (r.get("entmode") != 2 or ref(r["dimstyle"]) != styles.get(e["style"])
                or r["user_text"] != e["text"] or not equivalent(r["def_pt"], e["def"])
                or not equivalent([*r["text_midpt"], r["elevation"]], e["mid"])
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
    return expected_rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda", required=True)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--aligned", action="store_true")
    group.add_argument("--kind", choices=("linear", "aligned", "radial", "diametric", "angular", "angular3p", "ordinate"), default="linear")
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
            resaved_rows = inspect(args.dwgread, args.codec, result, version, True, kind)
            if kind in ("angular", "angular3p", "ordinate"):
                second = root / (version + "-second")
                second.mkdir()
                run(args.oda, str(outgoing), str(second), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
                second_rows = inspect(args.dwgread, args.codec, second / source.name, version, True, kind)
                if not equivalent(resaved_rows, second_rows):
                    raise AssertionError(("unstable ODA placement", version, resaved_rows, second_rows))
    print(f"6 {kind} dimension DWGs, 6 remapped replays and 6 ODA resaves passed")


if __name__ == "__main__":
    main()
