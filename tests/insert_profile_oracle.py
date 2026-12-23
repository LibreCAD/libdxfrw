#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded named-block INSERT profiles independently."""

import argparse
import json
import math
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run

NAME = "PROFILE_BLOCK"
LINE = (1, 2, 3, 4, 5, 6)


def profile(i):
    return (
        NAME,
        (i * 10 + 1, i * 3 + 2, i + 1),
        ((1, 1, 1), (2, 3, 4), (0.5, 0.75, 1.25))[i],
        (0, 0.5, 1.25)[i],
        (1, 1, 0, 0),
        (0, 1, 0) if i == 1 else (0, 0, 1),
    )


def check(actual, path):
    expected = [(profile(i), common(i)) for i in range(3)]
    if not equal(actual, expected):
        raise AssertionError((str(path), actual, expected))


def callbacks(codec, mode, path):
    lines = run(codec, mode, str(path)).splitlines()
    if lines[0].split() != ["L", *map(str, LINE)] or lines[1] != "B 1 1":
        raise AssertionError(("block", path, lines[:2]))
    result = []
    for line in lines[2:]:
        tag, name, *v = line.split()
        if tag != "I" or len(v) != 20:
            raise AssertionError(line)
        g = (
            name,
            tuple(map(float, v[:3])),
            tuple(map(float, v[3:6])),
            float(v[6]),
            tuple(map(float, v[7:11])),
            tuple(map(float, v[11:14])),
        )
        c = (int(v[14]), int(v[15]), float(v[16]), bool(int(v[17])), v[18], v[19])
        result.append((g, c))
    check(result, path)


def dxf_source(path, version, mode):
    import ezdxf

    doc = ezdxf.new(version)
    block = doc.blocks.new(NAME)
    block.add_line(LINE[:3], LINE[3:])
    for i in range(3):
        name, point, scale, angle, grid, normal = profile(i)
        color, weight, ltscale, visible, ltype, layer = common(i)
        attrs = dict(
            layer=layer,
            color=color,
            lineweight=weight,
            ltscale=ltscale,
            invisible=int(not visible),
            linetype=ltype,
            xscale=scale[0],
            yscale=scale[1],
            zscale=scale[2],
            rotation=math.degrees(angle),
            extrusion=normal,
        )
        doc.modelspace().add_blockref(name, point, dxfattribs=attrs)
    doc.saveas(path, fmt="bin" if mode == "binary" else "asc")


def dxf_inspect(path, version):
    import ezdxf

    doc = ezdxf.readfile(path)
    if doc.dxfversion != version:
        raise AssertionError(("version", path))
    block = doc.blocks[NAME]
    (line,) = list(block)
    if (
        line.dxftype() != "LINE"
        or line.dxf.owner != block.block_record_handle
        or not equal((*line.dxf.start, *line.dxf.end), LINE)
    ):
        raise AssertionError(("block content", path))
    space = doc.modelspace()
    result, handles = [], {line.dxf.handle}
    for ins in space:
        d = ins.dxf
        if (
            ins.dxftype() != "INSERT"
            or not d.handle
            or d.handle in handles
            or d.owner != space.block_record_handle
            or len(ins.attribs)
        ):
            raise AssertionError(("insert graph", path))
        handles.add(d.handle)
        g = (
            d.name,
            tuple(d.insert),
            (d.xscale, d.yscale, d.zscale),
            math.radians(d.rotation),
            (d.column_count, d.row_count, d.column_spacing, d.row_spacing),
            tuple(d.extrusion),
        )
        c = (d.color, d.lineweight, d.ltscale, not bool(d.invisible), d.linetype.upper(), d.layer)
        result.append((g, c))
    check(result, path)


def dwg_inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    by_handle = {ref(r["handle"]): r for r in records if r.get("handle")}
    if len(by_handle) != sum(bool(r.get("handle")) for r in records):
        raise AssertionError("duplicate handles")
    block_records = [r for r in records if r.get("object") == "BLOCK_HEADER"]
    blocks = {r["name"]: r for r in block_records}
    if len(blocks) != len(block_records):
        raise AssertionError(("duplicate block names", path))
    entities = [r for r in records if "entity" in r and r["entity"] not in ("BLOCK", "ENDBLK")]
    if sorted(r["entity"] for r in entities) != ["INSERT", "INSERT", "INSERT", "LINE"]:
        raise AssertionError(("unexpected entities", path))
    model, block = blocks["*Model_Space"], blocks[NAME]
    (layer,) = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    inserts = [r for r in records if r.get("entity") == "INSERT"]
    ids = [ref(r["handle"]) for r in inserts]

    def membership(owner, ordered):
        if version == "AC1015":
            if (ref(owner["first_entity"]), ref(owner["last_entity"])) != (ordered[0], ordered[-1]):
                raise AssertionError(("endpoints", path))
            for prev, h, nxt in zip([0] + ordered, ordered, ordered[1:] + [0]):
                row = by_handle[h]
                # Implicit links are bounded by the owner endpoints.
                actual = (
                    (h - 1 if prev else 0, h + 1 if nxt else 0)
                    if row["nolinks"]
                    else (ref(row["prev_entity"]), ref(row["next_entity"]))
                )
                if actual != (prev, nxt):
                    raise AssertionError(("neighbors", path, h, actual))
        elif [ref(h) for h in owner["entities"]] != ordered:
            raise AssertionError(("membership", path))

    membership(model, ids)
    (line,) = [r for r in records if r.get("entity") == "LINE"]
    membership(block, [ref(line["handle"])])
    if (
        line["entmode"] != 0
        or ref(line["ownerhandle"]) != ref(block["handle"])
        or ref(line["layer"]) != ref(layer["handle"])
        or not equal((*line["start"], *line["end"]), LINE)
    ):
        raise AssertionError(("line owner", path, line))
    result = []
    for i, r in enumerate(inserts):
        if (
            r["entmode"] != 2
            or ref(r["block_header"]) != ref(block["handle"])
            or ref(r["layer"]) != ref(layer["handle"])
            or r["has_attribs"]
        ):
            raise AssertionError(("insert target", path, i))
        grid = (
            r.get("num_cols", 1),
            r.get("num_rows", 1),
            r.get("col_spacing", 0),
            r.get("row_spacing", 0),
        )
        g = (
            NAME,
            tuple(r["ins_pt"]),
            tuple(r["scale"]),
            r["rotation"],
            grid,
            tuple(r["extrusion"]),
        )
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        if r["linewt"] != (29, 7, 11)[i]:
            raise AssertionError(("lineweight", path, i))
        c = (
            color,
            (-1, 25, 50)[i],
            r["ltype_scale"],
            not bool(r["invisible"]),
            ("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]],
            "0",
        )
        result.append((g, c))
    check(result, path)


def main():
    p = argparse.ArgumentParser()
    mode = p.add_mutually_exclusive_group(required=True)
    mode.add_argument("--dxf", action="store_true")
    mode.add_argument("--dwg", action="store_true")
    p.add_argument("--codec", required=True)
    p.add_argument("--dwgread")
    p.add_argument("--oda")
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        if a.dxf:
            count = 0
            for version, _ in VERSIONS:
                for mode in ("ascii", "binary"):
                    path = root / f"{version}-{mode}.dxf"
                    dxf_source(path, version, mode)
                    dxf_inspect(path, version)
                    callbacks(a.codec, "--read-dxf", path)
                    for outmode in ("ascii", "binary"):
                        out = root / f"out-{outmode}.dxf"
                        run(a.codec, "--project-dxf", version, str(path), str(out), outmode)
                        dxf_inspect(out, version)
                        callbacks(a.codec, "--read-dxf", out)
                        count += 1
            print(f"{count} independent INSERT DXF conversions passed")
        else:
            if not (a.dwgread and a.oda):
                p.error("--dwg requires --dwgread and --oda")
            generated = root / "generated"
            generated.mkdir()
            run(a.codec, "--write-dwg", str(generated))
            for version, year in VERSIONS:
                source = generated / (version + ".dwg")
                dwg_inspect(a.dwgread, source, version)
                callbacks(a.codec, "--read-dwg", source)
                incoming = root / (version + "-in")
                outgoing = root / (version + "-out")
                incoming.mkdir()
                outgoing.mkdir()
                (incoming / source.name).write_bytes(source.read_bytes())
                run(a.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
                out = outgoing / source.name
                if not out.is_file() or out.with_suffix(".dwg.err").exists():
                    raise AssertionError(("ODA refused", version))
                dwg_inspect(a.dwgread, out, version)
                callbacks(a.codec, "--read-dwg", out)
            print("6 generated INSERT DWGs and 6 ODA resaves passed")


if __name__ == "__main__":
    main()
