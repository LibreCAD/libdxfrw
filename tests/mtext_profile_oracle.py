#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded MTEXT content, attachment, spacing and orientation independently."""
import argparse
import json
import math
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run


def geometry(i):
    n = i + 1
    return ((n, 2*n, 0), (0, 0, 1), 1.5*n, 2.5*n,
            0 if i == 0 else 15*n, (1, 5, 9)[i], (1, 3, 5)[i], 1 if i == 0 else 1.25,
            1 if i == 0 else 2, ("plain", r"first\Psecond", r"last\Pline")[i], "STANDARD")


EXPECTED = [(geometry(i), common(i)) for i in range(3)]


def check(actual, path):
    if not equal(actual, EXPECTED):
        raise AssertionError((str(path), actual, EXPECTED))


def callbacks(codec, mode, path):
    actual = []
    for line in run(codec, mode, str(path)).splitlines():
        tag, *v = line.split()
        if tag != "M" or len(v) != 21:
            raise AssertionError(("callback fields", line))
        g = (tuple(map(float, v[:3])), tuple(map(float, v[3:6])),
             *map(float, v[6:9]), int(v[9]), int(v[10]), float(v[11]), int(v[12]), v[13], v[14].upper())
        c = (int(v[15]), int(v[16]), float(v[17]), bool(int(v[18])), v[19], v[20])
        actual.append((g, c))
    check(actual, path)


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    doc = ezdxf.new(version)
    for g, c in EXPECTED:
        color, weight, scale, visible, ltype, layer = c
        attr = dict(layer=layer, color=color, lineweight=weight, ltscale=scale,
                    invisible=int(not visible), linetype=ltype, insert=g[0],
                    extrusion=g[1], char_height=g[2], width=g[3], rotation=g[4],
                    attachment_point=g[5], flow_direction=g[6],
                    line_spacing_factor=g[7], line_spacing_style=g[8], style=g[10])
        doc.modelspace().add_mtext(g[9], dxfattribs=attr)
    if whole:
        doc.saveas(path, fmt="bin" if mode == "binary" else "asc")
        return
    with path.open("wb" if mode == "binary" else "w", **(
            {} if mode == "binary" else {"encoding": "ascii"})) as stream:
        writer = (BinaryTagWriter if mode == "binary" else TagWriter)(stream, dxfversion=version)
        if mode == "binary":
            writer.write_signature()
        for code, value in ((0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"),
                            (1, version), (0, "ENDSEC"), (0, "SECTION"), (2, "ENTITIES")):
            writer.write_tag2(code, value)
        for entity in doc.modelspace():
            entity.export_dxf(writer)
        writer.write_tag2(0, "ENDSEC")
        writer.write_tag2(0, "EOF")


def dxf_inspect(path, version):
    import ezdxf
    doc = ezdxf.readfile(path)
    if doc.dxfversion != version:
        raise AssertionError(("version", path))
    space = doc.modelspace()
    actual, handles = [], set()
    for entity in space:
        d = entity.dxf
        if (entity.dxftype() != "MTEXT" or not d.handle or d.handle in handles
                or d.owner != space.block_record_handle or d.layer not in doc.layers
                or d.style not in doc.styles):
            raise AssertionError(("DXF graph", path))
        handles.add(d.handle)
        angle = (math.degrees(math.atan2(d.text_direction.y, d.text_direction.x))
                 if d.hasattr("text_direction") else d.rotation)
        g = (tuple(d.insert), tuple(d.extrusion), d.char_height, d.width, angle,
             d.attachment_point, d.flow_direction, d.line_spacing_factor, d.line_spacing_style,
             entity.text, d.style.upper())
        c = (d.color, d.lineweight, d.ltscale, not bool(d.invisible), d.linetype.upper(), d.layer)
        actual.append((g, c))
    check(actual, path)


def dwg_inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    layer, = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    styles = {ref(r["handle"]): r["name"].upper() for r in records if r.get("object") == "STYLE"}
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    ids = [ref(r["handle"]) for r in entities]
    if len(ids) != 3 or len(set(ids)) != 3:
        raise AssertionError(("identities", path))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("legacy endpoints", path))
        for i, r in enumerate(entities):
            if not r.get("nolinks", 0):
                if (ref(r["prev_entity"]), ref(r["next_entity"])) != (ids[i-1] if i else 0, ids[i+1] if i < 2 else 0):
                    raise AssertionError(("legacy links", path, i))
            elif (i and ids[i-1] != ids[i]-1) or (i < 2 and ids[i+1] != ids[i]+1):
                raise AssertionError(("implicit links", path, i))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("model membership", path))
    actual = []
    for i, r in enumerate(entities):
        if r.get("entity") != "MTEXT" or r.get("entmode") != 2 or ref(r["layer"]) != ref(layer["handle"]):
            raise AssertionError(("DWG ownership", path))
        axis = r["x_axis_dir"]
        g = (tuple(r["ins_pt"]), tuple(r["extrusion"]), r["text_height"], r["rect_width"],
             math.degrees(math.atan2(axis[1], axis[0])), r["attachment"],
             r["flow_dir"], r["linespace_factor"], r["linespace_style"], r["text"], styles[ref(r["style"])])
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        if r["linewt"] != (29, 7, 11)[i]:
            raise AssertionError(("lineweight", path))
        c = (color, (-1, 25, 50)[i], r["ltype_scale"], not bool(r["invisible"]),
             ("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], "0")
        actual.append((g, c))
    check(actual, path)


def check_dxf(codec, root):
    for version, _ in VERSIONS:
        for mode in ("ascii", "binary"):
            for whole in (False, True):
                source = root / f"{version}-{mode}-{whole}.dxf"
                dxf_source(source, version, mode, whole)
                dxf_inspect(source, version)
                callbacks(codec, "--read-dxf", source)
                for out_mode in ("ascii", "binary"):
                    output = root / f"out-{out_mode}.dxf"
                    run(codec, "--project-dxf", version, str(source), str(output), out_mode)
                    dxf_inspect(output, version)
                    callbacks(codec, "--read-dxf", output)
    print("48 independent MTEXT DXF conversions passed")


def check_dwg(codec, reader, oda, root):
    generated = root / "generated"
    generated.mkdir()
    run(codec, "--write-dwg", str(generated))
    for version, year in VERSIONS:
        incoming, outgoing = root / (version + "-in"), root / (version + "-out")
        incoming.mkdir()
        outgoing.mkdir()
        source = generated / (version + ".dwg")
        dwg_inspect(reader, source, version)
        callbacks(codec, "--read-dwg", source)
        (incoming / source.name).write_bytes(source.read_bytes())
        run(oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
        result = outgoing / source.name
        if not result.is_file() or result.with_suffix(".dwg.err").exists():
            raise AssertionError(("ODA refused", version))
        dwg_inspect(reader, result, version)
        callbacks(codec, "--read-dwg", result)
    print("6 generated MTEXT DWGs and 6 ODA resaves passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--dxf", action="store_true")
    mode.add_argument("--dwg", action="store_true")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    if args.dwg and not (args.dwgread and args.oda):
        parser.error("--dwg requires --dwgread and --oda")
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        if args.dxf:
            check_dxf(args.codec, root)
        else:
            check_dwg(args.codec, args.dwgread, args.oda, root)


if __name__ == "__main__":
    main()
