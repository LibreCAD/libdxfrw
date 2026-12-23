#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded 2D and 3D POLYLINE profiles independently."""

import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run


def geometry(i, callback=False):
    header = (
        0 if i == 0 else 1 if i == 1 else 9,
        2.5 if i == 1 else 0,
        0.75 if i == 1 else 0,
        0.5 if i == 1 else 0,
        0.75 if i == 1 else 0,
        *((0, 1, 0) if i == 1 else (0, 0, 1)),
        4,
    )
    vertices = []
    for j in range(4):
        z = j + 1 if i == 2 else 2.5 if i == 1 and callback else 0
        start = (0 if j == 0 else 0.25 * j) if i == 1 else 0
        end = (0 if j == 3 else 0.5 * (j + 1)) if i == 1 else 0
        bulge = (0, 0.5, -0.25, 0)[j] if i == 1 else 0
        vertices.append(
            (32 if i == 2 else 0, i * 10 + j * 2 + 1, i * 3 + j * j + 2, z, start, end, bulge)
        )
    return header, vertices


def check(actual, path, callback=False):
    wanted = [(geometry(i, callback), common(i)) for i in range(3)]
    if not equal(actual, wanted):
        raise AssertionError((str(path), actual, wanted))


def callbacks(codec, mode, path):
    lines = run(codec, mode, str(path)).splitlines()
    result = []
    for line in lines:
        tag, *v = line.split()
        if tag == "P":
            if len(v) != 15:
                raise AssertionError(line)
            c = (int(v[9]), int(v[10]), float(v[11]), bool(int(v[12])), v[13], v[14])
            result.append(((tuple(map(float, v[:9])), []), c))
        elif tag == "V":
            result[-1][0][1].append(tuple(map(float, v)))
        else:
            raise AssertionError(line)
    check(result, path, mode == "--read-dwg")


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter

    doc = ezdxf.new(version)
    space = doc.modelspace()
    for i in range(3):
        (g, vertices) = geometry(i, False)
        color, weight, scale, visible, ltype, layer = common(i)
        attr = dict(
            layer=layer,
            color=color,
            lineweight=weight,
            ltscale=scale,
            invisible=int(not visible),
            linetype=ltype,
        )
        if i == 2:
            space.add_polyline3d([v[1:4] for v in vertices], close=True, dxfattribs=attr)
        else:
            attr.update(
                elevation=(0, 0, g[1]),
                thickness=g[2],
                default_start_width=g[3],
                default_end_width=g[4],
                extrusion=g[5:8],
            )
            space.add_polyline2d(
                [(*v[1:3], *v[4:]) for v in vertices],
                format="xyseb",
                close=bool(i),
                dxfattribs=attr,
            )
    if whole:
        doc.saveas(path, fmt="bin" if mode == "binary" else "asc")
        return
    with path.open(
        "wb" if mode == "binary" else "w", **({} if mode == "binary" else {"encoding": "ascii"})
    ) as stream:
        writer = (
            BinaryTagWriter(stream, dxfversion=version)
            if mode == "binary"
            else TagWriter(stream, dxfversion=version)
        )
        if mode == "binary":
            writer.write_signature()
        for code, value in (
            (0, "SECTION"),
            (2, "HEADER"),
            (9, "$ACADVER"),
            (1, version),
            (0, "ENDSEC"),
            (0, "SECTION"),
            (2, "ENTITIES"),
        ):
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
    result, handles = [], set()
    for p in space:
        d = p.dxf
        if (
            p.dxftype() != "POLYLINE"
            or not d.handle
            or d.handle in handles
            or d.owner != space.block_record_handle
        ):
            raise AssertionError(("graph", path, p.dxftype(), d.handle, d.owner))
        handles.add(d.handle)
        for vertex in p.vertices:
            child = vertex.dxf
            if not child.handle or child.handle in handles or child.owner != d.handle:
                raise AssertionError(("vertex graph", path, child.handle, child.owner))
            handles.add(child.handle)
        end = p.seqend.dxf
        if not end.handle or end.handle in handles or end.owner != space.block_record_handle:
            raise AssertionError(("seqend graph", path, end.handle, end.owner))
        handles.add(end.handle)
        flags = d.flags
        g = (
            flags,
            d.get("elevation", (0, 0, 0))[2],
            d.get("thickness", 0),
            d.get("default_start_width", 0),
            d.get("default_end_width", 0),
            *d.get("extrusion", (0, 0, 1)),
            len(p.vertices),
        )
        vertices = [
            (
                v.dxf.flags,
                *v.dxf.location,
                v.dxf.get("start_width", 0),
                v.dxf.get("end_width", 0),
                v.dxf.get("bulge", 0),
            )
            for v in p.vertices
        ]
        c = (
            d.get("color", 256),
            d.get("lineweight", -1),
            d.get("ltscale", 1),
            not bool(d.get("invisible", 0)),
            d.get("linetype", "BYLAYER").upper(),
            d.layer,
        )
        result.append(((g, vertices), c))
    check(result, path)


def dwg_inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    by_handle = {ref(r["handle"]): r for r in records if r.get("handle")}
    if len(by_handle) != sum(bool(r.get("handle")) for r in records):
        raise AssertionError("duplicate handles")
    (model,) = [
        r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"
    ]
    (layer,) = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    parents = [r for r in records if r.get("entity") in ("POLYLINE_2D", "POLYLINE_3D")]
    if len(parents) != 3:
        raise AssertionError(("parent count", path))
    ids = [ref(r["handle"]) for r in parents]
    def check_chain(order):
        for previous, handle, following in zip([0] + order, order, order[1:] + [0]):
            item = by_handle[handle]
            if item["nolinks"]:
                neighbors = (handle - 1, handle + 1)
            else:
                neighbors = (ref(item["prev_entity"]), ref(item["next_entity"]))
            if neighbors != (previous, following):
                raise AssertionError(("legacy neighbors", path, handle, neighbors))

    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("legacy endpoints", path))
        check_chain(ids)
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("membership", path))
    result = []
    used_children = set()
    for i, r in enumerate(parents):
        kind = "POLYLINE_3D" if i == 2 else "POLYLINE_2D"
        if r["entity"] != kind or r["entmode"] != 2 or ref(r["layer"]) != ref(layer["handle"]):
            raise AssertionError(("owner", path, i))
        if version == "AC1015":
            first, last = ref(r["first_vertex"]), ref(r["last_vertex"])
            child_ids = list(range(first, last + 1))
        else:
            child_ids = [ref(h) for h in r["vertex"]]
        if len(child_ids) != 4:
            raise AssertionError(("children", path, i))
        if version == "AC1015":
            check_chain(child_ids)
        vertices = []
        for handle in child_ids:
            v = by_handle[handle]
            if (
                v["entity"] != ("VERTEX_3D" if i == 2 else "VERTEX_2D")
                or ref(v["ownerhandle"]) != ids[i]
            ):
                raise AssertionError(("vertex owner", path, handle))
            vertices.append(
                (
                    v["flag"],
                    *v["point"],
                    v.get("start_width", 0),
                    v.get("end_width", 0),
                    v.get("bulge", 0),
                )
            )
        end = by_handle[ref(r["seqend"])]
        if end["entity"] != "SEQEND" or ref(end["ownerhandle"]) != ids[i]:
            raise AssertionError(("seqend", path, i))
        children = set(child_ids + [ref(r["seqend"])])
        if len(children) != 5 or used_children & children:
            raise AssertionError(("shared children", path, i))
        used_children.update(children)
        flags = r["flag"] | (8 if i == 2 else 0)
        g = (
            flags,
            r.get("elevation", 0),
            r.get("thickness", 0),
            r.get("start_width", 0),
            r.get("end_width", 0),
            *r.get("extrusion", (0, 0, 1)),
            len(vertices),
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
        result.append(((g, vertices), c))
    actual_children = {
        ref(r["handle"]) for r in records
        if r.get("entity") in ("VERTEX_2D", "VERTEX_3D", "SEQEND")
    }
    if used_children != actual_children:
        raise AssertionError(("orphan children", path))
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
                    for whole in (False, True):
                        path = root / f"{version}-{mode}-{whole}.dxf"
                        dxf_source(path, version, mode, whole)
                        dxf_inspect(path, version)
                        callbacks(a.codec, "--read-dxf", path)
                        for outmode in ("ascii", "binary"):
                            out = root / f"out-{outmode}.dxf"
                            run(a.codec, "--project-dxf", version, str(path), str(out), outmode)
                            dxf_inspect(out, version)
                            callbacks(a.codec, "--read-dxf", out)
                            count += 1
            print(f"{count} independent POLYLINE DXF conversions passed")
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
            print("6 generated POLYLINE DWGs and 6 ODA resaves passed")


if __name__ == "__main__":
    main()
