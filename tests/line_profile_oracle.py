#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare bounded LINE profiles with ezdxf, LibreDWG and ODA."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

VERSIONS = (("AC1015", 2000), ("AC1018", 2004), ("AC1021", 2007),
            ("AC1024", 2010), ("AC1027", 2013), ("AC1032", 2018))


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True, timeout=180).stdout


def profile(i):
    n = i + 1
    return ((n, 2*n, 3*n), (4*n, 5*n, 6*n), (0, 1, 1.5)[i],
            (0, 1, 0) if i == 1 else (0, 0, 1), (256, 1, 42)[i],
            (-1, 25, 50)[i], (1, 2.5, 0.5)[i], i != 1,
            ("BYLAYER", "BYBLOCK", "CONTINUOUS")[i], "0")


EXPECTED = [profile(i) for i in range(3)]


def callbacks(codec, mode, path):
    result = []
    for row in run(codec, mode, str(path)).splitlines():
        parts = row.split()
        if len(parts) != 17 or parts[0] != "L":
            raise AssertionError(("callback", row))
        v = list(map(float, parts[1:15]))
        result.append((tuple(v[:3]), tuple(v[3:6]), v[6], tuple(v[7:10]),
                       int(v[10]), int(v[11]), v[12], bool(v[13]), parts[15], parts[16]))
    if result != EXPECTED:
        raise AssertionError(("callbacks", path, result, EXPECTED))


def dxf_inspect(path, version):
    import ezdxf
    doc = ezdxf.readfile(path)
    if doc.dxfversion != version:
        raise AssertionError(("version", path, doc.dxfversion))
    space = doc.modelspace()
    rows, handles = [], set()
    for entity in space:
        if entity.dxftype() != "LINE":
            raise AssertionError(("entity", entity.dxftype()))
        d = entity.dxf
        if not d.handle or d.handle in handles or d.owner != space.block_record_handle or d.layer not in doc.layers:
            raise AssertionError(("DXF graph", path, d.handle, d.owner, d.layer))
        handles.add(d.handle)
        rows.append((tuple(d.start), tuple(d.end), d.thickness, tuple(d.extrusion),
                     d.color, d.lineweight, d.ltscale, not bool(d.invisible),
                     d.linetype.upper(), d.layer))
    if rows != EXPECTED:
        raise AssertionError(("DXF fields", path, rows, EXPECTED))


def dxf_source(path, version, mode, whole=False):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    doc = ezdxf.new(version)
    for start, end, thickness, extrusion, color, weight, scale, visible, ltype, layer in EXPECTED:
        doc.modelspace().add_line(start, end, dxfattribs={
            "layer": layer, "thickness": thickness, "extrusion": extrusion,
            "color": color, "lineweight": weight, "ltscale": scale,
            "invisible": int(not visible), "linetype": ltype})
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


def check_dxf(codec, root):
    count = 0
    for version, _ in VERSIONS:
        for input_mode in ("ascii", "binary"):
            for whole in (False, True):
                source = root / (version + "-" + input_mode + "-" + str(whole) + ".dxf")
                dxf_source(source, version, input_mode, whole)
                dxf_inspect(source, version)
                callbacks(codec, "--read-dxf", source)
                for output_mode in ("ascii", "binary"):
                    output = root / ("out-" + output_mode + ".dxf")
                    run(codec, "--project-dxf", version, str(source), str(output), output_mode)
                    dxf_inspect(output, version)
                    callbacks(codec, "--read-dxf", output)
                    count += 1
    print(f"{count} independent LINE DXF conversions passed")


def ref(value):
    if not isinstance(value, list) or len(value) < 3:
        raise AssertionError(("handle", value))
    return value[-1]


def dwg_inspect(dwgread, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    objects = json.loads(run(dwgread, "-O", "JSON", str(path)))["OBJECTS"]
    lines = [o for o in objects if o.get("entity") == "LINE"]
    model, = [o for o in objects if o.get("object") == "BLOCK_HEADER" and o["name"] == "*Model_Space"]
    layer, = [o for o in objects if o.get("object") == "LAYER" and o["name"] == "0"]
    identities = [ref(o["handle"]) for o in lines]
    if len(identities) != 3 or len(set(identities)) != 3:
        raise AssertionError(("DWG identities", path, identities))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (identities[0], identities[-1]):
            raise AssertionError(("legacy endpoints", path))
        for i, row in enumerate(lines):
            if not row.get("nolinks", 0):
                expected = (identities[i-1] if i else 0, identities[i+1] if i+1 < len(lines) else 0)
                if (ref(row["prev_entity"]), ref(row["next_entity"])) != expected:
                    raise AssertionError(("legacy links", path, i))
            elif ((i and identities[i-1] != identities[i]-1)
                  or (i+1 < len(lines) and identities[i+1] != identities[i]+1)):
                raise AssertionError(("implicit links", path, i))
    elif [ref(h) for h in model["entities"]] != identities:
        raise AssertionError(("model membership", path))
    for i, row in enumerate(lines):
        start, end, thickness, extrusion, color, _, scale, visible, _, _ = EXPECTED[i]
        color_value = row["color"]
        if isinstance(color_value, dict):
            color_value = color_value["index"]
        actual = (tuple(row["start"]), tuple(row["end"]), row["thickness"],
                  tuple(row["extrusion"]), color_value, row["linewt"],
                  row["ltype_scale"], not bool(row["invisible"]), row["ltype_flags"])
        wanted = (start, end, thickness, extrusion, color, (29, 7, 11)[i], scale, visible, i)
        if actual != wanted or row["entmode"] != 2 or ref(row["layer"]) != ref(layer["handle"]):
            raise AssertionError(("DWG fields or ownership", path, i, actual, wanted))


def check_dwg(codec, dwgread, oda, root):
    generated = root / "generated"
    generated.mkdir()
    run(codec, "--write-dwg", str(generated))
    for version, year in VERSIONS:
        incoming, outgoing = root / (version + "-in"), root / (version + "-out")
        incoming.mkdir()
        outgoing.mkdir()
        source = generated / (version + ".dwg")
        dwg_inspect(dwgread, source, version)
        callbacks(codec, "--read-dwg", source)
        (incoming / source.name).write_bytes(source.read_bytes())
        run(oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
        result = outgoing / source.name
        if not result.is_file() or result.with_suffix(".dwg.err").exists():
            raise AssertionError(("ODA refused", version))
        dwg_inspect(dwgread, result, version)
        callbacks(codec, "--read-dwg", result)
    print("6 generated LINE DWGs and 6 ODA resaves passed")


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
    with tempfile.TemporaryDirectory(prefix="line-profile-") as directory:
        if args.dxf:
            import ezdxf
            if ezdxf.__version__ != "1.4.4":
                raise AssertionError("requires ezdxf 1.4.4")
            check_dxf(args.codec, Path(directory))
        else:
            check_dwg(args.codec, args.dwgread, args.oda, Path(directory))


if __name__ == "__main__":
    main()
