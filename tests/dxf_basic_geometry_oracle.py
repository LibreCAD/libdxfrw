#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check basic geometry projection and ownership with an independent DXF codec."""
import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile

import ezdxf
from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
FIELDS = {
    "LINE": ("start", "end", "thickness", "extrusion"),
    "POINT": ("location", "thickness", "extrusion", "angle"),
    "CIRCLE": ("center", "radius", "thickness", "extrusion"),
    "ARC": ("center", "radius", "start_angle", "end_angle", "thickness", "extrusion"),
    "ELLIPSE": ("center", "major_axis", "ratio", "start_param", "end_param", "extrusion"),
    "RAY": ("start", "unit_vector"),
    "XLINE": ("start", "unit_vector"),
    "SOLID": ("vtx0", "vtx1", "vtx2", "vtx3", "thickness", "extrusion"),
    "3DFACE": ("vtx0", "vtx1", "vtx2", "vtx3", "invisible_edges"),
}


def generate(version):
    doc = ezdxf.new(version)
    for name in ("GEOM_A", "GEOM_B"):
        doc.layers.new(name)
    space = doc.modelspace()
    for i in (1, 2):
        attr = {"layer": "GEOM_A" if i == 1 else "GEOM_B"}
        p, q = (i, 2*i, 3*i), (4*i, 5*i, 6*i)
        space.add_line(p, q, dict(attr, thickness=0.5*i, extrusion=(0, 1, 0)))
        space.add_point(p, dict(attr, thickness=0.75*i, angle=30*i))
        space.add_circle(p, 2.5*i, dict(attr, thickness=0.5*i, extrusion=(0, 1, 0)))
        space.add_arc(p, 3.5*i, 20*i, 135*i, dxfattribs=dict(attr, thickness=0.25*i))
        space.add_ellipse(p, (2*i, 0, 0), 0.25*i, 0.375*i, 2.25*i,
                          dict(attr, extrusion=(0, 1, 0)))
        space.add_ray(p, (1, 2, 3), attr)
        space.add_xline(q, (3, 2, 1), attr)
        vertices = [(i, 2*i, 3*i), (4*i, 2*i, 3*i), (i, 5*i, 3*i), (4*i, 5*i, 3*i)]
        space.add_solid(vertices, dict(attr, thickness=0.5*i))
        space.add_3dface(vertices, dict(attr, invisible_edges=5 if i == 1 else 2))
    return doc


def write_source(path, version, mode):
    doc = generate(version)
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


def inspect(doc, require_layers=True):
    space = doc.modelspace()
    owner = space.block_record_handle
    result = []
    handles = set()
    for entity in space:
        kind = entity.dxftype()
        if kind not in FIELDS:
            raise AssertionError(("unexpected entity", kind))
        dxf = entity.dxf
        if not dxf.handle or dxf.handle in handles or dxf.owner != owner:
            raise AssertionError(("invalid identity or owner", kind, dxf.handle, dxf.owner, owner))
        handles.add(dxf.handle)
        if require_layers and dxf.layer not in doc.layers:
            raise AssertionError(("missing layer", dxf.layer))
        values = []
        for field in FIELDS[kind]:
            value = getattr(dxf, field)
            if hasattr(value, "__iter__") and not isinstance(value, str):
                value = tuple(value)
            values.append(value)
        result.append((kind, dxf.layer, values))
    if len(result) != 18:
        raise AssertionError(("entity count", len(result)))
    return result


def callback_geometry(doc):
    result = []
    for entity in doc.modelspace():
        kind, d = entity.dxftype(), entity.dxf
        def coords(*values):
            return tuple(component for value in values for component in value)
        if kind == "LINE":
            values = (*coords(d.start, d.end), d.thickness, *d.extrusion)
        elif kind == "POINT":
            values = (*d.location, d.thickness, *d.extrusion, math.radians(d.angle))
        elif kind in ("CIRCLE", "ARC"):
            values = (*d.center, d.radius, d.thickness, *d.extrusion)
            if kind == "ARC":
                values += (math.radians(d.start_angle), math.radians(d.end_angle))
        elif kind == "ELLIPSE":
            values = (*d.center, *d.major_axis, *d.extrusion, d.ratio, d.start_param, d.end_param)
        elif kind in ("RAY", "XLINE"):
            values = coords(d.start, d.unit_vector)
        elif kind == "SOLID":
            values = (*coords(d.vtx0, d.vtx1, d.vtx2, d.vtx3), d.thickness, *d.extrusion)
        else:
            values = (*coords(d.vtx0, d.vtx1, d.vtx2, d.vtx3), d.invisible_edges)
        result.append((kind, values))
    return result


def check_callbacks(reader, source, version, doc):
    names = dict(zip("LPCAERXSF", ("LINE", "POINT", "CIRCLE", "ARC", "ELLIPSE",
                                   "RAY", "XLINE", "SOLID", "3DFACE")))
    output = subprocess.check_output([reader, "--read-dxf", str(source), version],
                                     text=True, timeout=30)
    actual = []
    for line in output.splitlines():
        kind, *values = line.split()
        actual.append((names[kind], tuple(map(float, values))))
    expected = callback_geometry(doc)
    if not equal(actual, expected):
        raise AssertionError(("typed callbacks", version, actual, expected))


def check_dwg(reader, callback_reader, path, expected, version):
    if path.read_bytes()[:6] != version.encode("ascii"):
        raise AssertionError(("wrong DWG version", path, version))
    output = subprocess.check_output([reader, "-O", "JSON", str(path)],
                                     stderr=subprocess.PIPE, timeout=60)
    records = json.loads(output)["OBJECTS"]
    by_handle = {}
    for row in records:
        if "handle" in row:
            handle = row["handle"][-1]
            if not handle or handle in by_handle:
                raise AssertionError(("invalid DWG identity", handle))
            by_handle[handle] = row
    blocks = [r for r in records if r.get("object") == "BLOCK_HEADER"]
    model, = [r for r in blocks if r["name"] == "*Model_Space"]
    paper, = [r for r in blocks if r["name"] == "*Paper_Space"]
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    actual, handles = [], []
    for row in entities:
        kind = row["entity"]
        layer = by_handle[row["layer"][-1]]
        if row.get("entmode") != 2 or layer.get("object") != "LAYER":
            raise AssertionError(("invalid DWG owner or layer", kind))
        handles.append(row["handle"][-1])
        normal, thickness = row.get("extrusion", (0, 0, 1)), row.get("thickness", 0)
        if kind == "LINE":
            values = (*row["start"], *row["end"], thickness, *normal)
        elif kind == "POINT":
            values = (row["x"], row["y"], row["z"], thickness, *normal, row["x_ang"])
        elif kind in ("CIRCLE", "ARC"):
            values = (*row["center"], row["radius"], thickness, *normal)
            if kind == "ARC":
                values += (row["start_angle"], row["end_angle"])
        elif kind == "ELLIPSE":
            values = (*row["center"], *row["sm_axis"], *normal, row["axis_ratio"],
                      row["start_angle"], row["end_angle"])
        elif kind in ("RAY", "XLINE"):
            values = (*row["point"], *row["vector"])
        elif kind == "SOLID":
            values = (*[v for i in range(1, 5) for v in (*row[f"corner{i}"], row["elevation"])],
                      thickness, *normal)
        elif kind == "3DFACE":
            values = (*[v for i in range(1, 5) for v in row[f"corner{i}"]], row["invis_flags"])
        else:
            raise AssertionError(("unexpected DWG entity", kind))
        actual.append((kind, layer["name"], values))
    if not equal(actual, expected):
        for a, b in zip(actual, expected):
            if not equal(a, b):
                raise AssertionError(("DWG geometry", version, a, b))
        raise AssertionError(("DWG entity count", len(actual), len(expected)))
    names = dict(zip("LPCAERXSF", ("LINE", "POINT", "CIRCLE", "ARC", "ELLIPSE",
                                   "RAY", "XLINE", "SOLID", "3DFACE")))
    callbacks = subprocess.check_output([callback_reader, str(path)], text=True, timeout=60)
    decoded = []
    for line in callbacks.splitlines():
        kind, *values = line.split()
        decoded.append((names[kind], tuple(map(float, values))))
    if not equal(decoded, [(kind, values) for kind, _, values in expected]):
        raise AssertionError(("DWG typed callbacks", version, decoded))
    if version == "AC1015":
        if (model["first_entity"][-1], model["last_entity"][-1]) != (handles[0], handles[-1]):
            raise AssertionError("legacy model boundaries")
        if paper["first_entity"][-1] or paper["last_entity"][-1]:
            raise AssertionError("legacy paper boundaries")
        for i, row in enumerate(entities):
            if row.get("nolinks"):
                if ((i and handles[i-1] != handles[i]-1)
                        or (i+1 < len(handles) and handles[i+1] != handles[i]+1)):
                    raise AssertionError("invalid implicit DWG links")
            elif (row["prev_entity"][-1], row["next_entity"][-1]) != (
                    handles[i-1] if i else 0, handles[i+1] if i+1 < len(handles) else 0):
                raise AssertionError("invalid explicit DWG links")
    elif ([h[-1] for h in model.get("entities", [])] != handles or paper.get("entities", [])):
        raise AssertionError("modern DWG membership")
    return actual


def check_dwg_projection(projector, reader, oda, callback_reader):
    with tempfile.TemporaryDirectory(prefix="dxf-to-dwg-geometry-") as directory:
        root = Path(directory)
        source = root / "source.dxf"
        for version, year in zip(VERSIONS, (2000, 2004, 2007, 2010, 2013, 2018)):
            incoming, outgoing = (root / (version + suffix) for suffix in ("-in", "-out"))
            incoming.mkdir()
            outgoing.mkdir()
            expected = None
            for mode in ("ascii", "binary"):
                write_source(source, version, mode)
                doc = ezdxf.readfile(source)
                identities = inspect(doc, require_layers=False)
                expected = [(kind, layer, fields) for (kind, layer, _), (_, fields)
                            in zip(identities, callback_geometry(doc))]
                output = incoming / (mode + ".dwg")
                subprocess.run([projector, version, "dwg", str(source), str(output)],
                               check=True, timeout=60)
                check_dwg(reader, callback_reader, output, expected, version)
            subprocess.run([oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG",
                            "0", "1", "*.dwg"], check=True, capture_output=True, timeout=180)
            for mode in ("ascii", "binary"):
                output = outgoing / (mode + ".dwg")
                if not output.is_file() or output.with_suffix(".dwg.err").exists():
                    raise AssertionError(("ODA rejected DWG", version, mode))
                check_dwg(reader, callback_reader, output, expected, version)
        print("12 DXF-to-DWG projections and ODA resaves passed")


def equal(a, b):
    if isinstance(a, (tuple, list)) and isinstance(b, (tuple, list)):
        return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)
    return a == b


def main():
    if ezdxf.__version__ != "1.4.4":
        raise SystemExit("requires ezdxf 1.4.4")
    if len(sys.argv) == 6 and sys.argv[2] == "--dwg":
        check_dwg_projection(sys.argv[1], sys.argv[3], sys.argv[4], sys.argv[5])
        return
    if len(sys.argv) != 3:
        raise SystemExit("requires projection and callback reader executables")
    with tempfile.TemporaryDirectory(prefix="dxf-basic-geometry-") as directory:
        source, output = (Path(directory) / name for name in ("input.dxf", "output.dxf"))
        count = 0
        for version in VERSIONS:
            for incoming in ("ascii", "binary"):
                write_source(source, version, incoming)
                source_doc = ezdxf.readfile(source)
                expected = inspect(source_doc, require_layers=False)
                check_callbacks(sys.argv[2], source, version, source_doc)
                for outgoing in ("ascii", "binary"):
                    subprocess.run([sys.argv[1], version, outgoing, str(source), str(output)],
                                   check=True, timeout=30)
                    doc = ezdxf.readfile(output)
                    if doc.dxfversion != version:
                        raise AssertionError(("version", doc.dxfversion, version))
                    actual = inspect(doc)
                    if not equal(actual, expected):
                        for a, b in zip(actual, expected):
                            if not equal(a, b):
                                raise AssertionError((version, incoming, outgoing, a, b))
                        raise AssertionError("geometry count mismatch")
                    audit = doc.audit()
                    if audit.errors or audit.fixes:
                        raise AssertionError(("DXF audit", audit.errors, audit.fixes))
                    count += 1
        print(f"{count} independent DXF geometry and ownership conversions passed")


if __name__ == "__main__":
    main()
