#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check POINT, CIRCLE and ARC geometry and display profiles independently."""
import argparse
import json
import math
from pathlib import Path
import subprocess
import tempfile

VERSIONS = (("AC1015", 2000), ("AC1018", 2004), ("AC1021", 2007),
            ("AC1024", 2010), ("AC1027", 2013), ("AC1032", 2018))
KINDS = ("POINT", "CIRCLE", "ARC")
COUNTS = {"POINT": 8, "CIRCLE": 8, "ARC": 10}


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True, timeout=180).stdout


def common(i):
    return ((256, 1, 42)[i], (-1, 25, 50)[i], (1, 2.5, 0.5)[i], i != 1,
            ("BYLAYER", "BYBLOCK", "CONTINUOUS")[i], "0")


def geometry(kind, i):
    n = i + 1
    center = (n, 2*n, 3*n)
    thickness = 0 if i == 0 else 0.5*n
    normal = (1, 0, 0) if kind == "POINT" and i == 1 else (0, 0, 1)
    if kind == "POINT":
        return (*center, thickness, *normal, 0 if i == 0 else 0.375*n)
    if kind == "CIRCLE":
        return (*center, 2.5*n, thickness, *normal)
    return (*center, 3.5*n, thickness, *normal, 0 if i == 0 else 0.375*n, 0.75*n)


EXPECTED = [(kind, geometry(kind, i), common(i)) for kind in KINDS for i in range(3)]


def equal(a, b):
    if isinstance(a, (tuple, list)) and isinstance(b, (tuple, list)):
        return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    if isinstance(a, (float, int)) and isinstance(b, (float, int)):
        return math.isclose(a, b, rel_tol=1e-10, abs_tol=1e-10)
    return a == b


def check(actual, path):
    if not equal(actual, EXPECTED):
        raise AssertionError((str(path), actual, EXPECTED))


def callbacks(codec, mode, path):
    result = []
    for line in run(codec, mode, str(path)).splitlines():
        tag, *values = line.split()
        kind = {"P": "POINT", "C": "CIRCLE", "A": "ARC"}[tag]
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
        if kind == "POINT":
            space.add_point(g[:3], dict(attr, thickness=g[3], extrusion=g[4:7],
                                      angle=math.degrees(g[7])))
        elif kind == "CIRCLE":
            space.add_circle(g[:3], g[3], dict(attr, thickness=g[4], extrusion=g[5:8]))
        else:
            space.add_arc(g[:3], g[3], math.degrees(g[8]), math.degrees(g[9]),
                          dxfattribs=dict(attr, thickness=g[4], extrusion=g[5:8]))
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
        if kind == "POINT":
            g = (*d.location, d.thickness, *d.extrusion, math.radians(d.angle))
        elif kind in ("CIRCLE", "ARC"):
            g = (*d.center, d.radius, d.thickness, *d.extrusion)
            if kind == "ARC":
                g += (math.radians(d.start_angle), math.radians(d.end_angle))
        else:
            raise AssertionError(("DXF type", path, kind))
        result.append((kind, g, (d.color, d.lineweight, d.ltscale, not bool(d.invisible),
                                 d.linetype.upper(), d.layer)))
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
    print(f"{count} independent POINT/CIRCLE/ARC DXF conversions passed")


def ref(value):
    if not isinstance(value, list) or len(value) < 3:
        raise AssertionError(("handle", value))
    return value[-1]


def dwg_inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    layer, = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    ids = [ref(r["handle"]) for r in entities]
    if len(ids) != 9 or len(set(ids)) != 9:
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
        if kind == "POINT":
            g = (r["x"], r["y"], r["z"], thickness, *normal, r["x_ang"])
        elif kind in ("CIRCLE", "ARC"):
            g = (*r["center"], r["radius"], thickness, *normal)
            if kind == "ARC":
                g += (r["start_angle"], r["end_angle"])
        else:
            raise AssertionError(("DWG type", path, kind))
        index = len(result) % 3
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        weight = (-1, 25, 50)[index]
        # DWG lineweight uses the indexed 29/7/11 representation.
        if r["linewt"] != (29, 7, 11)[index]:
            raise AssertionError(("DWG lineweight", path, r["linewt"], weight))
        result.append((kind, g, (color, weight, r["ltype_scale"], not bool(r["invisible"]),
                                 ("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], "0")))
    check(result, path)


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
    print("6 generated POINT/CIRCLE/ARC DWGs and 6 ODA resaves passed")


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
