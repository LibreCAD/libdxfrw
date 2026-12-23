#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check unannotated LEADER geometry and DIMSTYLE references independently."""
import argparse
import json
from pathlib import Path
import tempfile
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from round_geometry_profile_oracle import VERSIONS, ref, run


def expected(version):
    result = []
    for i in range(3):
        n = i + 1
        result.append(dict(
            style="STANDARD" if i == 2 else "LEADER_CUSTOM",
            flag=3, path=int(i == 1), arrow=int(i != 1), hook=int(i != 1),
            hookflag=1, blockColor=7, annotationHandle=0,
            height=0, width=0,
            origin=[n, 2*n, 3*n], normal=[0, 0, 1], horizontal=[1, 0, 0],
            block=[0.5*n, n, 1.5*n], annotation=[2*n, 3*n, 4*n],
            vertices=[[n+j, 2*n+j, 3*n+j] for j in range(i+2)],
            color=(256, 1, 42)[i], weight=(-1, 25, 50)[i],
            scale=(1, 2.5, 0.5)[i], visible=int(i != 1),
            linetype=("BYLAYER", "BYBLOCK", "CONTINUOUS")[i], layer="0"))
    return result


def dxf_expected(version):
    result = expected(version)
    for i, entry in enumerate(result):
        entry.update(origin=[0, 0, 0], height=0.5*(i+1), width=2*(i+1))
    return result


def dxf_source(path, version, mode, whole):
    import ezdxf
    from ezdxf.lldxf.tagwriter import BinaryTagWriter, TagWriter
    doc = ezdxf.new(version)
    doc.dimstyles.new("LEADER_CUSTOM")
    for e in dxf_expected(version):
        attrs = dict(color=e["color"], lineweight=e["weight"], ltscale=e["scale"],
                     invisible=1-e["visible"], linetype=e["linetype"], layer=e["layer"],
                     has_arrowhead=e["arrow"], path_type=e["path"], annotation_type=3,
                     hookline_direction=e["hook"], has_hookline=1,
                     text_height=e["height"], text_width=e["width"], block_color=7,
                     normal_vector=e["normal"], horizontal_direction=e["horizontal"],
                     leader_offset_block_ref=e["block"],
                     leader_offset_annotation_placement=e["annotation"])
        doc.modelspace().add_leader(e["vertices"], dimstyle=e["style"], dxfattribs=attrs)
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


def dxf_inspect(path, version, require_styles=True):
    import ezdxf
    doc = ezdxf.readfile(path)
    if doc.dxfversion != version:
        raise AssertionError(("version", path, doc.dxfversion))
    space = doc.modelspace()
    handles, actual = set(), []
    for entity in space:
        d = entity.dxf
        if (entity.dxftype() != "LEADER" or not d.handle or d.handle in handles
                or d.owner != space.block_record_handle or d.layer not in doc.layers
                or (require_styles and d.dimstyle not in doc.dimstyles)
                or d.annotation_handle not in (None, "0", 0)):
            raise AssertionError(("DXF graph", path, entity.dxftype(), d.all_existing_dxf_attribs()))
        handles.add(d.handle)
        actual.append(dict(style=d.dimstyle.upper(), flag=d.annotation_type,
            path=d.path_type, arrow=d.has_arrowhead, hook=d.hookline_direction,
            hookflag=d.has_hookline, blockColor=d.block_color, annotationHandle=0,
            height=d.text_height, width=d.text_width, origin=[0, 0, 0],
            normal=list(d.normal_vector), horizontal=list(d.horizontal_direction),
            block=list(d.leader_offset_block_ref),
            annotation=list(d.leader_offset_annotation_placement),
            vertices=[list(v) for v in entity.vertices], color=d.color, weight=d.lineweight,
            scale=d.ltscale, visible=int(not d.invisible), linetype=d.linetype.upper(), layer=d.layer))
    if actual != dxf_expected(version):
        raise AssertionError(("DXF fields", path, actual, dxf_expected(version)))


def check_dxf(codec, root):
    count = 0
    for version, _ in VERSIONS:
        for mode in ("ascii", "binary"):
            for whole in (False, True):
                source = root / f"{version}-{mode}-{whole}.dxf"
                dxf_source(source, version, mode, whole)
                dxf_inspect(source, version, require_styles=whole)
                check_dxf_callbacks(codec, source, version)
                for output_mode in ("ascii", "binary"):
                    output = root / f"out-{output_mode}.dxf"
                    run(codec, "--project-dxf", version, str(source), str(output), output_mode)
                    dxf_inspect(output, version)
                    check_dxf_callbacks(codec, output, version)
                    count += 1
    print(f"{count} independent LEADER DXF conversions passed")


def check_dxf_callbacks(codec, path, version):
    actual = [json.loads(line) for line in run(codec, "--read-dxf", str(path)).splitlines()]
    for entry in actual:
        entry["style"] = entry["style"].upper()
    if actual != dxf_expected(version):
        raise AssertionError(("DXF callbacks", path, actual, dxf_expected(version)))


def check_callbacks(codec, path, version):
    actual = [json.loads(line) for line in run(codec, "--read-dwg", str(path)).splitlines()]
    if actual != expected(version):
        raise AssertionError(("callbacks", path, actual, expected(version)))


def inspect(reader, path, version):
    if path.read_bytes()[:6] != version.encode():
        raise AssertionError(("version", path))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    model, = [r for r in records if r.get("object") == "BLOCK_HEADER" and r["name"] == "*Model_Space"]
    layer, = [r for r in records if r.get("object") == "LAYER" and r["name"] == "0"]
    styles = {r["name"].upper(): ref(r["handle"]) for r in records if r.get("object") == "DIMSTYLE"}
    if not all(name in styles for name in ("STANDARD", "LEADER_CUSTOM")):
        raise AssertionError(("styles", path, styles))
    entities = [r for r in records if r.get("entity") not in (None, "BLOCK", "ENDBLK")]
    if len(entities) != 3 or any(r["entity"] != "LEADER" for r in entities):
        raise AssertionError(("entities", path))
    ids = [ref(r["handle"]) for r in entities]
    if len(set(ids)) != 3:
        raise AssertionError(("duplicate handles", path))
    if version == "AC1015":
        if (ref(model["first_entity"]), ref(model["last_entity"])) != (ids[0], ids[-1]):
            raise AssertionError(("endpoints", path))
        for i, r in enumerate(entities):
            neighbors = (ids[i-1] if i else 0, ids[i+1] if i+1 < len(ids) else 0)
            if r.get("nolinks", 0):
                actual = (ids[i]-1 if i else 0, ids[i]+1 if i+1 < len(ids) else 0)
            else:
                actual = ref(r["prev_entity"]), ref(r["next_entity"])
            if actual != neighbors:
                raise AssertionError(("neighbors", path, actual, neighbors))
    elif [ref(h) for h in model["entities"]] != ids:
        raise AssertionError(("membership", path))
    for r, e in zip(entities, expected(version)):
        if (r.get("entmode") != 2 or ref(r["layer"]) != ref(layer["handle"])
                or ref(r["dimstyle"]) != styles[e["style"]]
                or ref(r["associated_annotation"]) != 0):
            raise AssertionError(("references", path, r))
        color = r["color"]
        if isinstance(color, dict):
            color = color["index"]
        index = len(r["points"]) - 2
        actual = dict(style=e["style"], flag=r["annot_type"], path=r["path_type"],
            arrow=r["arrowhead_on"], hook=r["hookline_dir"],
            height=r.get("box_height", 0), width=r.get("box_width", 0),
            origin=r["origin"], normal=r["extrusion"], horizontal=r["x_direction"],
            block=r["inspt_offset"], annotation=r["endptproj"], vertices=r["points"],
            color=color, weight=(-1, 25, 50)[index], scale=r["ltype_scale"],
            visible=int(not r["invisible"]),
            linetype=("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], layer="0")
        wire_expected = {key: value for key, value in e.items()
                         if key not in ("hookflag", "blockColor", "annotationHandle")}
        if actual != wire_expected or r["linewt"] != (29, 7, 11)[index]:
            raise AssertionError(("wire fields", path, actual, e, r["linewt"]))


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
            check_dxf(args.codec, root)
            return
        if not (args.dwgread and args.oda):
            parser.error("DWG checks require --dwgread and --oda")
        generated = root / "generated"
        generated.mkdir()
        run(args.codec, "--write-dwg", str(generated))
        for version, year in VERSIONS:
            source = generated / (version + ".dwg")
            inspect(args.dwgread, source, version)
            check_callbacks(args.codec, source, version)
            incoming, outgoing = root / (version + "-in"), root / (version + "-out")
            incoming.mkdir()
            outgoing.mkdir()
            (incoming / source.name).write_bytes(source.read_bytes())
            run(args.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
            result = outgoing / source.name
            if not result.is_file() or result.with_suffix(".dwg.err").exists():
                raise AssertionError(("ODA refused", version))
            inspect(args.dwgread, result, version)
            check_callbacks(args.codec, result, version)
            replay = root / (version + "-replayed.dwg")
            run(args.codec, "--replay-dwg", version, str(source), str(replay))
            inspect(args.dwgread, replay, version)
            check_callbacks(args.codec, replay, version)
            retry = root / (version + "-retry.dwg")
            retry.write_bytes(b"prior destination")
            run(args.codec, "--reject-unknown", version, str(retry))
            inspect(args.dwgread, retry, version)
            check_callbacks(args.codec, retry, version)
    print("6 generated LEADER DWGs, 6 ODA resaves, 6 remapped replays and 6 same-writer retries passed")


if __name__ == "__main__":
    main()
