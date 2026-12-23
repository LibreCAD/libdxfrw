#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded LWPOLYLINE vertex and display profiles independently."""
import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run


def geometry(i):
    flags = (0, 1, 128)[i]
    elevation = (0, 2.5, -1)[i]
    thickness = (0, 0.75, 0)[i]
    width = (0, 0, 1.25)[i]
    normal = (0, 1, 0) if i == 2 else (0, 0, 1)
    vertices = []
    for j in range(4):
        start = (0 if j == 0 else 0.25*j) if i == 1 else 0
        end = (0 if j == 3 else 0.5*(j+1)) if i == 1 else 0
        bulge = (0, 0.5, -0.25, 0)[j] if i == 1 else 0
        vertices.append((i*10+j*2+1, i*3+j*j+2, start, end, bulge, 0))
    return (flags, elevation, thickness, width, *normal, 4, 4,
            *(value for vertex in vertices for value in vertex))


EXPECTED = [(geometry(i), common(i)) for i in range(3)]


def expected(identifiers=False):
    result = []
    for geometry, common in EXPECTED:
        values = list(geometry)
        if identifiers:
            for j in range(4):
                values[14 + 6*j] = 100 + j
        result.append((tuple(values), common))
    return result


def check(actual, path, identifiers=False):
    wanted = expected(identifiers)
    if not equal(actual, wanted):
        raise AssertionError((str(path), actual, wanted))


def callbacks(codec, mode, path, identifiers=False):
    actual = []
    for line in run(codec, mode, str(path)).splitlines():
        tag, *values = line.split()
        if tag != "W" or len(values) != 39:
            raise AssertionError(("callback fields", line))
        c = (int(values[33]), int(values[34]), float(values[35]),
             bool(int(values[36])), values[37], values[38])
        actual.append((tuple(map(float, values[:33])), c))
    check(actual, path, identifiers)


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    doc = ezdxf.new(version)
    space = doc.modelspace()
    for g, c in EXPECTED:
        color, weight, scale, visible, ltype, layer = c
        attr = dict(layer=layer, color=color, lineweight=weight, ltscale=scale,
                    invisible=int(not visible), linetype=ltype, flags=int(g[0]),
                    elevation=g[1], thickness=g[2], const_width=g[3], extrusion=g[4:7])
        points = [g[j:j+5] for j in range(9, 33, 6)]
        entity = space.add_lwpolyline(points, format="xyseb", dxfattribs=attr)
        entity.dxf.flags = int(g[0])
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
        for entity in space:
            entity.export_dxf(writer)
        writer.write_tag2(0, "ENDSEC")
        writer.write_tag2(0, "EOF")


def dxf_inspect(path, version):
    import ezdxf
    doc = ezdxf.readfile(path)
    if doc.dxfversion != version:
        raise AssertionError(("version", path, doc.dxfversion))
    space = doc.modelspace()
    actual, handles = [], set()
    for entity in space:
        d = entity.dxf
        if (entity.dxftype() != "LWPOLYLINE" or not d.handle or d.handle in handles
                or d.owner != space.block_record_handle or d.layer not in doc.layers):
            raise AssertionError(("DXF graph", path, entity.dxftype(), d.handle, d.owner))
        handles.add(d.handle)
        points = list(entity.get_points("xyseb"))
        g = (d.flags, d.elevation, d.thickness, d.const_width, *d.extrusion,
             len(points), len(points), *(v for p in points for v in (*p, 0)))
        c = (d.color, d.lineweight, d.ltscale, not bool(d.invisible), d.linetype.upper(), d.layer)
        actual.append((g, c))
    check(actual, path)


def dwg_inspect(reader, path, version, identifiers=False):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    layer, = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    ids = [ref(r["handle"]) for r in entities]
    if len(ids) != 3 or len(set(ids)) != 3:
        raise AssertionError(("identities", path, ids))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("legacy endpoints", path))
        for i, r in enumerate(entities):
            if not r.get("nolinks", 0):
                links = (ref(r["prev_entity"]), ref(r["next_entity"]))
                if links != (ids[i-1] if i else 0, ids[i+1] if i+1 < len(ids) else 0):
                    raise AssertionError(("legacy links", path, i))
            elif (i and ids[i-1] != ids[i]-1) or (i+1 < len(ids) and ids[i+1] != ids[i]+1):
                raise AssertionError(("implicit links", path, i))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("model membership", path))
    actual = []
    for i, r in enumerate(entities):
        if r.get("entity") != "LWPOLYLINE" or r.get("entmode") != 2 or ref(r["layer"]) != ref(layer["handle"]):
            raise AssertionError(("DWG ownership", path, r))
        points, widths = r["points"], r.get("widths") or []
        bulges, ids = r.get("bulges") or [], r.get("vertexids") or []
        if any(len(values) > len(points) for values in (widths, bulges, ids)):
            raise AssertionError(("vertex arrays", path))
        flag = int(bool(r["flag"] & 512)) | (128 if r["flag"] & 256 else 0)
        vertices = []
        for j, (x, y) in enumerate(points):
            w = widths[j] if j < len(widths) else {}
            vertices.extend((x, y, w.get("start", 0), w.get("end", 0),
                             bulges[j] if j < len(bulges) else 0, ids[j] if j < len(ids) else 0))
        g = (flag, r.get("elevation", 0), r.get("thickness", 0), r.get("const_width", 0),
             *r.get("extrusion", (0, 0, 1)), len(points), len(points), *vertices)
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        if r["linewt"] != (29, 7, 11)[i]:
            raise AssertionError(("lineweight", path, r["linewt"]))
        c = (color, (-1, 25, 50)[i], r["ltype_scale"], not bool(r["invisible"]),
             ("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], "0")
        actual.append((g, c))
    check(actual, path, identifiers)


def check_dxf(codec, root):
    count = 0
    for version, _ in VERSIONS:
        for mode in ("ascii", "binary"):
            for whole in (False, True):
                source = root / f"{version}-{mode}-{whole}.dxf"
                dxf_source(source, version, mode, whole)
                dxf_inspect(source, version)
                callbacks(codec, "--read-dxf", source)
                for output_mode in ("ascii", "binary"):
                    output = root / f"out-{output_mode}.dxf"
                    run(codec, "--project-dxf", version, str(source), str(output), output_mode)
                    dxf_inspect(output, version)
                    callbacks(codec, "--read-dxf", output)
                    count += 1
    print(f"{count} independent LWPOLYLINE DXF conversions passed")


def check_dwg(codec, reader, oda, root, identifiers=False):
    generated = root / "generated"
    generated.mkdir()
    run(codec, "--write-dwg-ids" if identifiers else "--write-dwg", str(generated))
    for version, year in VERSIONS:
        incoming, outgoing = root / (version + "-in"), root / (version + "-out")
        incoming.mkdir()
        outgoing.mkdir()
        source = generated / (version + ".dwg")
        has_ids = identifiers and year >= 2010
        dwg_inspect(reader, source, version, has_ids)
        callbacks(codec, "--read-dwg", source, has_ids)
        (incoming / source.name).write_bytes(source.read_bytes())
        run(oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
        result = outgoing / source.name
        if not result.is_file() or result.with_suffix(".dwg.err").exists():
            raise AssertionError(("ODA refused", version))
        dwg_inspect(reader, result, version, has_ids)
        callbacks(codec, "--read-dwg", result, has_ids)
    print("6 generated LWPOLYLINE DWGs and 6 ODA resaves passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--dxf", action="store_true")
    mode.add_argument("--dwg", action="store_true")
    mode.add_argument("--dwg-ids", action="store_true")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    if (args.dwg or args.dwg_ids) and not (args.dwgread and args.oda):
        parser.error("--dwg requires --dwgread and --oda")
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        if args.dxf:
            check_dxf(args.codec, root)
        else:
            check_dwg(args.codec, args.dwgread, args.oda, root, args.dwg_ids)


if __name__ == "__main__":
    main()
