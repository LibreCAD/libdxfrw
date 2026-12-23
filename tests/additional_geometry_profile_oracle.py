#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded ELLIPSE, RAY, XLINE, SOLID, 3DFACE and TRACE profiles."""
import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run

KINDS = ("ELLIPSE", "RAY", "XLINE", "SOLID", "3DFACE", "TRACE")
TAGS = dict(zip("ERXSFT", KINDS))
COUNTS = dict(zip(KINDS, (12, 6, 6, 16, 13, 16)))


def geometry(kind, i):
    n = i + 1
    center = (n, 2*n, 3*n)
    vertices = (*center, 4*n, 2*n, 3*n, n, 5*n, 3*n, 4*n, 5*n, 3*n)
    if kind == "ELLIPSE":
        return (*center, 2*n, 0, 0, 0, 0, 1, 0.25*n, 0 if i == 0 else 0.375*n,
                6.283185307179586 if i == 0 else 0.75*n)
    if kind in ("RAY", "XLINE"):
        return (*center, *((0, 1, 0) if kind == "RAY" else (1, 0, 0)))
    if kind in ("SOLID", "TRACE"):
        return (*vertices, 0 if i == 0 else 0.5*n, 0, 0, 1)
    return (*vertices, (0, 5, 10)[i])


EXPECTED = [(kind, geometry(kind, i), common(i)) for kind in KINDS for i in range(3)]


def check(actual, path):
    if not equal(actual, EXPECTED):
        raise AssertionError((str(path), actual, EXPECTED))


def callbacks(codec, mode, path):
    result = []
    for line in run(codec, mode, str(path)).splitlines():
        tag, *values = line.split()
        kind = TAGS[tag]
        size = COUNTS[kind]
        if len(values) != size + 6:
            raise AssertionError(("callback fields", line))
        g = tuple(map(float, values[:size]))
        c = (int(values[size]), int(values[size+1]), float(values[size+2]),
             bool(int(values[size+3])), values[size+4], values[size+5])
        result.append((kind, g, c))
    check(result, path)


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    doc = ezdxf.new(version)
    space = doc.modelspace()
    for kind, g, c in EXPECTED:
        color, weight, scale, visible, ltype, layer = c
        attr = dict(layer=layer, color=color, lineweight=weight, ltscale=scale,
                    invisible=int(not visible), linetype=ltype)
        if kind == "ELLIPSE":
            space.add_ellipse(g[:3], g[3:6], g[9], g[10], g[11],
                              dict(attr, extrusion=g[6:9]))
        elif kind == "RAY":
            space.add_ray(g[:3], g[3:6], attr)
        elif kind == "XLINE":
            space.add_xline(g[:3], g[3:6], attr)
        elif kind in ("SOLID", "TRACE"):
            add = space.add_solid if kind == "SOLID" else space.add_trace
            add([g[i:i+3] for i in range(0, 12, 3)],
                dict(attr, thickness=g[12], extrusion=g[13:16]))
        else:
            space.add_3dface([g[i:i+3] for i in range(0, 12, 3)],
                             dict(attr, invisible_edges=int(g[12])))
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
    handles, result = set(), []
    for entity in space:
        kind, d = entity.dxftype(), entity.dxf
        if not d.handle or d.handle in handles or d.owner != space.block_record_handle or d.layer not in doc.layers:
            raise AssertionError(("DXF graph", path, kind, d.handle, d.owner))
        handles.add(d.handle)
        if kind == "ELLIPSE":
            g = (*d.center, *d.major_axis, *d.extrusion, d.ratio, d.start_param, d.end_param)
        elif kind in ("RAY", "XLINE"):
            g = (*d.start, *d.unit_vector)
        elif kind in ("SOLID", "TRACE", "3DFACE"):
            g = (*d.vtx0, *d.vtx1, *d.vtx2, *d.vtx3)
            if kind in ("SOLID", "TRACE"):
                g += (d.thickness, *d.extrusion)
            else:
                g += (d.invisible_edges,)
        else:
            raise AssertionError(("DXF type", path, kind))
        result.append((kind, g, (d.color, d.lineweight, d.ltscale, not bool(d.invisible),
                                 d.linetype.upper(), d.layer)))
    check(result, path)


def dwg_inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    layer, = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    ids = [ref(r["handle"]) for r in entities]
    if len(ids) != 3 * len(KINDS) or len(set(ids)) != len(ids):
        raise AssertionError(("identities", path, ids))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("legacy endpoints", path))
        for i, r in enumerate(entities):
            if not r.get("nolinks", 0):
                wanted = (ids[i-1] if i else 0, ids[i+1] if i+1 < len(ids) else 0)
                if (ref(r["prev_entity"]), ref(r["next_entity"])) != wanted:
                    raise AssertionError(("legacy links", path, i))
            elif (i and ids[i-1] != ids[i]-1) or (i+1 < len(ids) and ids[i+1] != ids[i]+1):
                raise AssertionError(("implicit links", path, i))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("model membership", path))
    result = []
    for r in entities:
        kind = r["entity"]
        if r.get("entmode") != 2 or ref(r["layer"]) != ref(layer["handle"]):
            raise AssertionError(("DWG ownership", path, kind))
        normal, thickness = tuple(r.get("extrusion", (0, 0, 1))), r.get("thickness", 0)
        if kind == "ELLIPSE":
            g = (*r["center"], *r["sm_axis"], *normal, r["axis_ratio"], r["start_angle"], r["end_angle"])
        elif kind in ("RAY", "XLINE"):
            g = (*r["point"], *r["vector"])
        elif kind in ("SOLID", "TRACE"):
            g = (*[v for i in range(1, 5) for v in (*r[f"corner{i}"], r["elevation"])], thickness, *normal)
        elif kind == "3DFACE":
            g = (*[v for i in range(1, 5) for v in r[f"corner{i}"]], r.get("invis_flags", 0))
        else:
            raise AssertionError(("DWG type", path, kind))
        i = len(result) % 3
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        if r["linewt"] != (29, 7, 11)[i]:
            raise AssertionError(("DWG lineweight", path, r["linewt"]))
        result.append((kind, g, (color, (-1, 25, 50)[i], r["ltype_scale"], not bool(r["invisible"]),
                                 ("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], "0")))
    check(result, path)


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
    print(f"{count} independent ELLIPSE/RAY/XLINE/SOLID/3DFACE/TRACE DXF conversions passed")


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
    print("6 generated geometry DWGs and 6 ODA resaves passed")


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
