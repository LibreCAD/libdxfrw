#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check bounded SPLINE profiles independently."""

import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run


def profile(i, mode):
    flags = (8, 12, 0)[i]
    normal = (0, 0, 1) if i < 2 or mode == "dxf" else (0, 0, 0)
    tolerances = (0.0002, 0.0003, 1e-7) if i < 2 else (1e-7, 1e-7, 0.0004)
    tangents = ((0, 0, 0), (0, 0, 0)) if i < 2 else ((1, 2, 3), (2, 3, 4))
    knots = [0, 0, 0, 0, 1, 1, 1, 1] if i < 2 else []
    weights = [1, 0.75, 2, 1] if i == 1 else []
    controls = [(i * 10 + j * 2, j * j + 1, 0) for j in range(4)] if i < 2 else []
    fits = [(20 + j * 2, j * j + 1, j) for j in range(4)] if i == 2 else []
    return (flags, 3, *tolerances, normal, *tangents, knots, weights, controls, fits)


def check(actual, path, mode):
    expected = [(profile(i, mode), common(i)) for i in range(3)]
    if not equal(actual, expected):
        raise AssertionError((str(path), actual, expected))


def callbacks(codec, mode, path):
    lines = iter(run(codec, mode, str(path)).splitlines())
    result = []
    for line in lines:
        tag, *v = line.split()
        if tag != "S" or len(v) != 25:
            raise AssertionError(line)
        flags, degree = int(v[0]), int(v[1])
        if mode == "--read-dwg" and int(v[2]) != (2 if len(result) == 2 else 1):
            raise AssertionError(("scenario", path, v[2]))
        tol = tuple(map(float, v[3:6]))
        normal, start, end = (tuple(map(float, v[n : n + 3])) for n in (6, 9, 12))
        nk, nw, nc, nf = map(int, v[15:19])
        c = (int(v[19]), int(v[20]), float(v[21]), bool(int(v[22])), v[23], v[24])

        def numbers(expected_tag, count):
            t, *values = next(lines).split()
            if t != expected_tag or len(values) != count:
                raise AssertionError((path, t, count, values))
            return list(map(float, values))

        knots, weights = numbers("K", nk), numbers("W", nw)
        controls = [numbers("C", 3) for _ in range(nc)]
        fits = [numbers("F", 3) for _ in range(nf)]
        result.append(
            ((flags, degree, *tol, normal, start, end, knots, weights, controls, fits), c)
        )
    check(result, path, "dwg" if mode == "--read-dwg" else "dxf")


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter

    doc = ezdxf.new(version)
    space = doc.modelspace()
    for i in range(3):
        flags, degree, tk, tc, tf, normal, start, end, knots, weights, controls, fits = profile(
            i, "dxf"
        )
        color, weight, scale, visible, ltype, layer = common(i)
        attrs = dict(
            layer=layer,
            color=color,
            lineweight=weight,
            ltscale=scale,
            invisible=int(not visible),
            linetype=ltype,
            flags=flags,
            degree=degree,
            knot_tolerance=tk,
            control_point_tolerance=tc,
            fit_tolerance=tf,
            extrusion=normal,
        )
        if i == 2:
            attrs.update(start_tangent=start, end_tangent=end)
        s = space.new_entity("SPLINE", dxfattribs=attrs)
        s.knots = knots
        s.weights = weights
        s.control_points = controls
        s.fit_points = fits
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
    for s in space:
        d = s.dxf
        if (
            s.dxftype() != "SPLINE"
            or not d.handle
            or d.handle in handles
            or d.owner != space.block_record_handle
        ):
            raise AssertionError(("graph", path, s.dxftype(), d.handle, d.owner))
        handles.add(d.handle)
        g = (
            d.flags,
            d.degree,
            d.knot_tolerance,
            d.control_point_tolerance,
            d.fit_tolerance,
            tuple(d.get("extrusion", (0, 0, 1))),
            tuple(d.get("start_tangent", (0, 0, 0))),
            tuple(d.get("end_tangent", (0, 0, 0))),
            list(s.knots),
            list(s.weights),
            list(map(tuple, s.control_points)),
            list(map(tuple, s.fit_points)),
        )
        c = (d.color, d.lineweight, d.ltscale, not bool(d.invisible), d.linetype.upper(), d.layer)
        result.append((g, c))
    check(result, path, "dxf")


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
    splines = [r for r in records if r.get("entity") == "SPLINE"]
    ids = [ref(r["handle"]) for r in splines]
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("endpoints", path))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("membership", path))
    result = []
    for i, r in enumerate(splines):
        if (
            r["entmode"] != 2
            or ref(r["layer"]) != ref(layer["handle"])
            or r["scenario"] != (2 if i == 2 else 1)
        ):
            raise AssertionError(("owner or scenario", path, i))
        if i < 2:
            flags = 8 | int(r["closed_b"]) | (int(r["periodic"]) << 1) | (int(r["rational"]) << 2)
            controls = [tuple(p[k] for k in ("x", "y", "z")) for p in r["ctrl_pts"]]
            weights = [p["w"] for p in r["ctrl_pts"]] if r["weighted"] else []
            g = (
                flags,
                r["degree"],
                r["knot_tol"],
                r["ctrl_tol"],
                1e-7,
                (0, 0, 1),
                (0, 0, 0),
                (0, 0, 0),
                r["knots"],
                weights,
                controls,
                [],
            )
        else:
            g = (
                4 if r.get("splineflags", 0) & 4 else 0,
                r["degree"],
                1e-7,
                1e-7,
                r["fit_tol"],
                (0, 0, 0),
                tuple(r["beg_tan_vec"]),
                tuple(r["end_tan_vec"]),
                [],
                [],
                [],
                r["fit_pts"],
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
    check(result, path, "dwg")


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
            print(f"{count} independent SPLINE DXF conversions passed")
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
                incoming, outgoing = root / (version + "-in"), root / (version + "-out")
                incoming.mkdir()
                outgoing.mkdir()
                (incoming / source.name).write_bytes(source.read_bytes())
                run(a.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
                out = outgoing / source.name
                if not out.is_file() or out.with_suffix(".dwg.err").exists():
                    raise AssertionError(("ODA refused", version))
                dwg_inspect(a.dwgread, out, version)
                callbacks(a.codec, "--read-dwg", out)
            print("6 generated SPLINE DWGs and 6 ODA resaves passed")


if __name__ == "__main__":
    main()
