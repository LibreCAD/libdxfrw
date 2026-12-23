#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify bounded TOLERANCE geometry and DIMSTYLE references independently."""
import argparse
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, ref, run


def expected():
    return [dict(style="STANDARD" if i == 2 else "TOL_CUSTOM", text=f"POS {i+1}",
                 insert=[i+1, 2*(i+1), 3*(i+1)], xdir=[1, 0, 0], normal=[0, 0, 1],
                 color=(256, 1, 42)[i], weight=(-1, 25, 50)[i], scale=(1, 2.5, 0.5)[i],
                 visible=int(i != 1), linetype=("BYLAYER", "BYBLOCK", "CONTINUOUS")[i],
                 layer="0") for i in range(3)]


def callbacks(codec, mode, path):
    actual = [json.loads(line) for line in run(codec, mode, str(path)).splitlines()]
    if actual != expected():
        raise AssertionError(("callbacks", path, actual, expected()))


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    doc = ezdxf.new(version)
    doc.dimstyles.new("TOL_CUSTOM")
    for e in expected():
        doc.modelspace().new_entity("TOLERANCE", dict(
            dimstyle=e["style"], content=e["text"], insert=e["insert"],
            x_axis_vector=e["xdir"], extrusion=e["normal"], color=e["color"],
            lineweight=e["weight"], ltscale=e["scale"], invisible=1-e["visible"],
            linetype=e["linetype"], layer=e["layer"]))
    if whole:
        doc.saveas(path, fmt="bin" if mode == "binary" else "asc")
        return
    with path.open("wb" if mode == "binary" else "w", **(
            {} if mode == "binary" else {"encoding": "ascii"})) as stream:
        writer = BinaryTagWriter(stream, dxfversion=version) if mode == "binary" else TagWriter(stream, dxfversion=version)
        if mode == "binary":
            writer.write_signature()
        for code, value in ((0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"),
                            (1, version), (0, "ENDSEC"), (0, "SECTION"), (2, "ENTITIES")):
            writer.write_tag2(code, value)
        for entity in doc.modelspace():
            entity.export_dxf(writer)
        writer.write_tag2(0, "ENDSEC")
        writer.write_tag2(0, "EOF")


def dxf_inspect(path, version, full):
    import ezdxf
    doc = ezdxf.readfile(path)
    if doc.dxfversion != version:
        raise AssertionError(("version", path, doc.dxfversion))
    space = doc.modelspace()
    handles, actual = set(), []
    for entity in space:
        d = entity.dxf
        if (entity.dxftype() != "TOLERANCE" or not d.handle or d.handle in handles
                or d.owner != space.block_record_handle or d.layer not in doc.layers
                or (full and d.dimstyle not in doc.dimstyles)):
            raise AssertionError(("DXF graph", path, entity.dxftype(), d.all_existing_dxf_attribs()))
        handles.add(d.handle)
        actual.append(dict(style=d.dimstyle.upper(), text=d.content, insert=list(d.insert),
                           xdir=list(d.x_axis_vector), normal=list(d.extrusion), color=d.color,
                           weight=d.lineweight, scale=d.ltscale, visible=int(not d.invisible),
                           linetype=d.linetype.upper(), layer=d.layer))
    if actual != expected():
        raise AssertionError(("DXF fields", path, actual, expected()))


def inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    layer, = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    styles = {r["name"].upper(): ref(r["handle"]) for r in records if r.get("object") == "DIMSTYLE"}
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    if len(entities) != 3 or any(r["entity"] != "TOLERANCE" for r in entities):
        raise AssertionError(("entities", path, entities))
    ids = [ref(r["handle"]) for r in entities]
    if len(set(ids)) != 3:
        raise AssertionError(("duplicate handles", path))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("endpoints", path))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("membership", path))
    for i, (r, e) in enumerate(zip(entities, expected())):
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        actual = dict(style=e["style"] if ref(r["dimstyle"]) == styles.get(e["style"]) else None,
                      text=r["text_value"], insert=r["ins_pt"], xdir=r["x_direction"],
                      normal=r["extrusion"], color=color, weight=(-1, 25, 50)[i],
                      scale=r["ltype_scale"], visible=int(not r["invisible"]),
                      linetype=("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], layer="0")
        if (actual != e or r["linewt"] != (29, 7, 11)[i]
                or r.get("entmode") != 2 or ref(r["layer"]) != ref(layer["handle"])):
            raise AssertionError(("wire fields", path, actual, e, r))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dxf", action="store_true")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--oda")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        if args.dxf:
            count = 0
            for version, _ in VERSIONS:
                for mode in ("ascii", "binary"):
                    for whole in (False, True):
                        source = root / f"{version}-{mode}-{whole}.dxf"
                        dxf_source(source, version, mode, whole)
                        dxf_inspect(source, version, whole)
                        callbacks(args.codec, "--read-dxf", source)
                        for output_mode in ("ascii", "binary"):
                            output = root / f"out-{output_mode}.dxf"
                            run(args.codec, "--project-dxf", version, str(source), str(output), output_mode)
                            dxf_inspect(output, version, True)
                            callbacks(args.codec, "--read-dxf", output)
                            count += 1
            print(f"{count} independent TOLERANCE DXF conversions passed")
            return
        if not (args.dwgread and args.oda):
            parser.error("DWG checks require --dwgread and --oda")
        generated = root / "generated"
        generated.mkdir()
        run(args.codec, "--write-dwg", str(generated))
        for version, year in VERSIONS:
            source = generated / (version + ".dwg")
            inspect(args.dwgread, source, version)
            callbacks(args.codec, "--read-dwg", source)
            incoming, outgoing = root / (version + "-in"), root / (version + "-out")
            incoming.mkdir()
            outgoing.mkdir()
            (incoming / source.name).write_bytes(source.read_bytes())
            run(args.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
            result = outgoing / source.name
            if not result.is_file() or result.with_suffix(".dwg.err").exists():
                raise AssertionError(("ODA refused", version))
            inspect(args.dwgread, result, version)
            callbacks(args.codec, "--read-dwg", result)
            replay = root / (version + "-replayed.dwg")
            run(args.codec, "--replay-dwg", version, str(source), str(replay))
            inspect(args.dwgread, replay, version)
            callbacks(args.codec, "--read-dwg", replay)
            retry = root / (version + "-retry.dwg")
            retry.write_bytes(b"prior destination")
            run(args.codec, "--reject-unknown", version, str(retry))
            inspect(args.dwgread, retry, version)
            callbacks(args.codec, "--read-dwg", retry)
    print("6 generated TOLERANCE DWGs, 6 ODA resaves, 6 remapped replays and 6 retries passed")


if __name__ == "__main__":
    main()
