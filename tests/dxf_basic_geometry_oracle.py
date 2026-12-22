#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check basic geometry projection and ownership with an independent DXF codec."""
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


def equal(a, b):
    if isinstance(a, (tuple, list)) and isinstance(b, (tuple, list)):
        return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)
    return a == b


def main():
    if len(sys.argv) != 3 or ezdxf.__version__ != "1.4.4":
        raise SystemExit("requires ezdxf 1.4.4 and projection executable")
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
