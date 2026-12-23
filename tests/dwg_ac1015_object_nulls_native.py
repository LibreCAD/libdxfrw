#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check Legacy ownership, MATERIAL, LIGHTLIST and RENDERENTRY across ODA resave."""
import argparse
import json
import math
from pathlib import Path
import subprocess
import tempfile


def read_objects(path, dwgread, version):
    with path.open("rb") as stream:
        if stream.read(6) != version:
            raise ValueError(f"wrong DWG version in {path}")
    result = subprocess.run([dwgread, "-O", "JSON", str(path)], check=True,
                            capture_output=True, timeout=60)
    return json.loads(result.stdout)["OBJECTS"]


def check(path, dwgread, version):
    objects = read_objects(path, dwgread, version)
    root, = [o for o in objects if o.get("object") == "DICTIONARY" and o["handle"][-1] == 12]
    dictionary, = [o for o in objects if o.get("object") == "DICTIONARY" and o["handle"][-1] == 256]
    record, = [o for o in objects if o.get("object") == "XRECORD" and o["handle"][-1] == 257]
    if (root["items"]["EXTRA"][-1] != 256 or dictionary["ownerhandle"][-1] != 12
            or dictionary["items"]["RECORD"][-1] != 257 or record["ownerhandle"][-1] != 256
            or record["xdata"] != [[1, "Payload"]]):
        raise ValueError(f"incorrect dictionary and XRECORD graph in {path}")
    layer, = [o for o in objects if o.get("object") == "LAYER" and o["name"] == "Witness"]
    color = layer["color"]
    if (layer["ownerhandle"][-1] != 2 or layer["ltype"][-1] != 17
            or layer["xref"] != [5, 0, 0, 0]
            or (version == b"AC1015" and layer["plotstyle"] != [5, 0, 0, 0])
            or (color if isinstance(color, int) else int(color["rgb"], 16)) not in (5, 0xC3000005)):
        raise ValueError(f"incorrect user layer in {path}")
    if path.name == "graph.dwg":
        check_graph(objects, root, dictionary, version)
    return layer["handle"][-1]


def check_settings(objects, root, dictionary, version, source, slot=None):
    def get(kind, handle):
        found, = [o for o in objects if o.get("object", o.get("entity")) == kind
                  and o["handle"][-1] == handle]
        return found

    variable = get("DICTIONARYVAR", 523)
    if (dictionary["items"]["Caption"] != [2, 2, 523, 523]
            or variable["ownerhandle"] != [4, 2, 256, 256]
            or variable["schema"] != 7 or variable["strvalue"] != "Bridge deck"):
        raise ValueError("incorrect DICTIONARYVAR owner, schema or value")
    defaults, unit = get("DICTIONARYWDFLT", 526), get("DICTIONARYVAR", 527)
    if (root["items"]["Defaults"][-1] != 526 or defaults["ownerhandle"][-1] != 12
            or defaults["cloning"] != 1 or defaults["is_hardowner"] != 1
            or defaults["items"]["Units"] != [2, 2, 527, 527]
            or defaults["defaultid"] != [5, 2, 527, 527]
            or unit["ownerhandle"][-1] != 526 or unit["strvalue"] != "Metric"
            or (source and defaults["items"]["Empty"] != [2, 0, 0, 0])):
        raise ValueError("incorrect DICTIONARYWDFLT items, default pointer or value")

    order, model, second = get("SORTENTSTABLE", 528), get("BLOCK_HEADER", 23), get("LINE", 769)
    members = ([model["first_entity"][-1], model["last_entity"][-1]] if version == b"AC1015"
               else [h[-1] for h in model["entities"]])
    if (dictionary["items"]["Order"] != [2, 2, 528, 528]
            or order["ownerhandle"] != [4, 2, 256, 256] or order["block_owner"] != [4, 1, 23, 23]
            or order["sort_ents"] != [[0, 2, 769, 769], [0, 2, 768, 768]]
            or order["ents"] != [[4, 2, 768, 768], [4, 2, 769, 769]]
            or members != [768, 769] or second["entmode"] != 2
            or second["start"] != [0, 0, 0] or second["end"] != [3, 2, 1]):
        raise ValueError("incorrect SORTENTSTABLE keys, entity order or model geometry")

    listing, field = get("FIELDLIST", 529), get("FIELD", 530)
    if (root["items"]["ACAD_FIELDLIST"] != [2, 2, 529, 529]
            or listing["ownerhandle"][-1] != 12 or listing["unknown"] != 0
            or listing["fields"] != [[4, 2, 530, 530]]
            or dictionary["items"]["Width"] != [2, 2, 530, 530]
            or field["ownerhandle"][-1] != 256 or field["id"] != "ACAD"
            or field["code"] != "DeckWidth" or field["value.data_type"] != 1
            or field["value.data_long"] != 42 or field["value_string"] != "42"
            or field["value_string_length"] != 2):
        raise ValueError("incorrect FIELDLIST member, FIELD owner, evaluator or stored value")

    raster, wipeout = get("RASTERVARIABLES", 531), get("WIPEOUTVARIABLES", 532)
    if (root["items"]["ACAD_IMAGE_VARS"] != [2, 2, 531, 531]
            or root["items"]["ACAD_WIPEOUT_VARS"] != [2, 2, 532, 532]
            or raster["ownerhandle"][-1] != 12 or wipeout["ownerhandle"][-1] != 12
            or raster["class_version"] != 1 or raster["image_frame"] != 1
            or raster["image_quality"] != 1 or raster["units"] != 4
            or wipeout["display_frame"] != 1):
        raise ValueError("incorrect raster or wipeout variables")

    visual = get("VISUALSTYLE", 533)
    brightness = "display_brightness_bl" if version < b"AC1024" else "display_brightness"
    if (dictionary["items"]["View"][-1] != 533 or visual["ownerhandle"][-1] != 256
            or visual["description"] != "Bridge profile" or visual["style_type"] != 1
            or visual["face_lighting_model"] != 2 or visual["face_opacity"] != 0.75
            or visual["face_specular"] != 0.25 or visual["edge_model"] != 1
            or visual["edge_style"] != 2 or visual["edge_opacity"] != 0.5
            or visual["edge_isolines"] != 3 or visual["display_settings"] != 4
            or visual[brightness] != 1):
        raise ValueError("incorrect VISUALSTYLE owner, face, edge or display fields")
    if source and slot:
        for item in (variable, defaults, unit, order, listing, field, raster, wipeout, visual):
            if bool(item.get("is_xdic_missing", 0)) != (slot == "missing"):
                raise ValueError(f"incorrect {item['object']} extension dictionary slot")


def check_graph(objects, root, dictionary, version):
    def get(kind, handle):
        found, = [o for o in objects if o.get("object", o.get("entity")) == kind
                  and o["handle"][-1] == handle]
        return found

    # ODA drops empty dictionary slots on resave. Require their soft-owner
    # spelling in the source and the live XRECORD in both files.
    if version == b"AC1015":
        for name in ("EMPTY", "LAST"):
            if dictionary["items"][name] != [2, 0, 0, 0]:
                raise ValueError(f"wrong null item role for {name}")
    layouts, sheet = get("DICTIONARY", 512), get("LAYOUT", 513)
    paper = get("BLOCK_HEADER", 24)
    if (root["items"]["ACAD_LAYOUT"][-1] != 512 or layouts["ownerhandle"][-1] != 12
            or layouts["items"]["Sheet"][-1] != 513 or sheet["ownerhandle"][-1] != 512
            or sheet["layout_name"] != "Sheet" or sheet["tab_order"] != 1
            or sheet["block_header"][-1] != 24 or paper["layout"][-1] != 513
            or sheet["active_viewport"] != [4, 0, 0, 0]
            or any(sheet[k] != [5, 0, 0, 0] for k in ("base_ucs", "named_ucs"))
            or sheet["plotsettings.canonical_media_name"] != "A4"
            or sheet["plotsettings.paper_width"] != 210
            or sheet["plotsettings.paper_height"] != 297 or sheet["EXTMAX"] != [100, 100, 0]):
        raise ValueError("incorrect sheet geometry, references or reciprocal paper-space link")
    groups, group, line = get("DICTIONARY", 13), get("GROUP", 514), get("LINE", 768)
    if (root["items"]["ACAD_GROUP"][-1] != 13 or groups["ownerhandle"][-1] != 12
            or groups["items"]["Collection"][-1] != 514 or group["ownerhandle"][-1] != 13
            or group["name"] != "Member" or group["groups"] != [[5, 2, 768, 768]]
            or line["entmode"] != 2 or line["start"] != [0, 0, 0] or line["end"] != [1, 2, 3]):
        raise ValueError("incorrect group dictionary, member or geometry")
    styles, style = get("DICTIONARY", 515), get("MLINESTYLE", 516)
    if (root["items"]["ACAD_MLINESTYLE"][-1] != 515 or styles["ownerhandle"][-1] != 12
            or styles["items"]["Rail"][-1] != 516 or style["ownerhandle"][-1] != 515
            or style["name"] != "Rail" or style["description"] != "Twin offsets"
            or not math.isclose(style["start_angle"], math.pi / 4)
            or not math.isclose(style["end_angle"], math.pi / 2)
            or [e["offset"] for e in style["lines"]] != [0.5, -0.5]):
        raise ValueError("incorrect MLINESTYLE dictionary, angles or offsets")
    for index, element in enumerate(style["lines"], start=1):
        if version == b"AC1015":
            if element["lt_index"] != 0 or element["color"] != index:
                raise ValueError("incorrect R2000 MLINESTYLE linetype index or color")
        elif (element["lt_ltype"] != [5, 1, 17, 17]
              or int(element["color"]["rgb"], 16) != 0xC3000000 + index):
            raise ValueError("incorrect resaved MLINESTYLE linetype handle or color")
    leader = get("MLEADERSTYLE", 521)
    if (dictionary["items"]["Leader"][-1] != 521 or leader["ownerhandle"][-1] != 256
            or leader["description"] != "Leader style" or leader["text_default"] != "Default"
            or leader["text_height"] != 2.5 or leader["landing_gap"] != 0.25
            or any(leader[key] != [5, 0, 0, 0]
                   for key in ("line_type", "arrow_head", "text_style", "block"))):
        raise ValueError("incorrect MLEADERSTYLE references, description or dimensions")
    for index, key in enumerate(("line_color", "text_color", "block_color"), start=41):
        color = leader[key]
        actual = color if version == b"AC1015" else int(color["rgb"], 16)
        expected = index if version == b"AC1015" else 0xC3000000 + index
        if actual != expected:
            raise ValueError(f"incorrect MLEADERSTYLE {key}")

    check_settings(objects, root, dictionary, version, version == b"AC1015")
    preset = get("RENDERSETTINGS", 534)
    flags = ("fog_enabled", "fog_background_enabled", "backfaces_enabled", "environ_image_enabled")
    if (dictionary["items"]["Render"][-1] != 534 or preset["ownerhandle"][-1] != 256
            or preset["name"] != "Elevation" or preset["description"] != "Bridge deck"
            or preset["class_version"] != 1 or preset["display_index"] != 2
            or [preset[key] for key in flags] != [1, 0, 1, 0]):
        raise ValueError("incorrect RENDERSETTINGS preset")

    check_entry(get("RENDERENTRY", 535), dictionary)


def check_entry(entry, dictionary):
    times = [entry[f"{prefix}_{key}"] for prefix in ("start", "end")
             for key in ("year", "month", "day", "hour", "minute", "second", "msec")]
    counts = ("memory_amount", "material_count", "light_count", "triangle_count", "display_index")
    if (dictionary["items"]["Image"][-1] != 535 or entry["handle"][-1] != 535
            or entry["ownerhandle"][-1] != dictionary["handle"][-1] or entry["class_version"] != 1
            or entry["image_file_name"] != "Bridge.png" or entry["preset_name"] != "Elevation"
            or entry["view_name"] != "Plan" or entry["dimension_x"] != 1920
            or entry["dimension_y"] != 1080 or entry["render_time"] != 1.5
            or times != [2025, 4, 5, 13, 14, 15, 125, 2025, 4, 5, 13, 14, 16, 625]
            or [entry[key] for key in counts] != [17, 4, 2, 8192, 7]):
        raise ValueError("incorrect RENDERENTRY timestamps, duration or counters")


def check_material(material, root):
    if (root["items"]["Aggregate"][-1] != 536 or material["ownerhandle"][-1] != 12
            or material["name"] != "Aggregate" or material["description"] != "Stone"
            or material["specular_gloss_factor"] != 0.5 or material["opacity_percent"] != 1
            or material["refraction_index"] != 1 or material["diffuse_color.rgb"] != 0xC2FFFFFF):
        raise ValueError("incorrect material identity, ownership or default surface")
    for channel in ("ambient", "diffuse", "specular"):
        if (material[channel + "_color.flag"] != int(channel == "diffuse")
                or material[channel + "_color.factor"] != 1):
            raise ValueError(f"incorrect {channel} color")
    for channel in ("diffuse", "specular", "reflection", "opacity", "bump", "refraction"):
        prefix = channel + "map."
        if (material[prefix + "filename"] != ""
                or material[prefix + "transmatrix"] != [int(i % 5 == 0) for i in range(16)]
                or any(material[prefix + k] != 1 for k in
                       ("source", "projection", "tiling", "autotransform", "blendfactor"))):
            raise ValueError(f"incorrect {channel} map")


def check_light_dxf(path, empty):
    # Check ODA's rendering of the inline reference independently of both DWG readers.
    lines = path.read_bytes().splitlines()
    if len(lines) % 2:
        raise ValueError(f"incomplete DXF group in {path}")
    groups = [(int(code), value.strip()) for code, value in zip(lines[::2], lines[1::2])]
    start, = [i for i, pair in enumerate(groups) if pair == (0, b"LIGHTLIST")]
    stop = next(i for i in range(start + 1, len(groups)) if groups[i][0] == 0)
    record = groups[start:stop]
    body = record[record.index((100, b"AcDbLightList")) + 1:]
    expected = [(90, b"1"), (90, b"0" if empty else b"1")]
    if not empty:
        expected.extend([(5, b"300"), (1, b"Desk")])
    if (5, b"310") not in record or (330, b"C") not in record or body != expected:
        raise ValueError(f"incorrect ODA light references in {path}")


def check_record(objects, root, path, mode, original, sizes, writer):
    parent, = [o for o in objects if o.get("object") == "DICTIONARY" and o["handle"][-1] == 256]
    record, = [o for o in objects if o.get("object") == "XRECORD" and o["handle"][-1] == 257]
    line, = [o for o in objects if o.get("entity") == "LINE"]
    tagged = mode in ("tagged", "both")
    trailing = mode in ("tail", "both")
    payload = [[1, "Payload"], [310, "010203"]]
    if tagged:
        payload.append([330, 768])
    if (root["items"]["EXTRA"][-1] != 256 or parent["ownerhandle"][-1] != 12
            or parent["items"]["RECORD"] != [2, 2, 257, 257]
            or record["ownerhandle"][-1] != 256 or record["cloning"] != 0
            or record["xdata"] != payload or line["handle"][-1] != 768 or line["end"] != [1, 2, 3]):
        raise ValueError(f"incorrect XRECORD data or reference in {path}")
    if original and (parent["items"]["EMPTY"] != [2, 0, 0, 0]
                     or parent.get("is_xdic_missing") != record.get("is_xdic_missing")):
        raise ValueError(f"incorrect dictionary slots in {path}")

    # LibreDWG exposes tagged data but omits the untagged handle from JSON.
    # Compare with the no-reference twin for this version and XDic slot.
    # RS 330 + RLL adds ten data bytes. H(4, 0x300) adds three handle bytes.
    if mode == "none":
        sizes.update({key: record[key] for key in ("size", "bitsize", "xdata_size")})
    data_bytes = 10 if tagged else 0
    tail_bytes = record["size"] - sizes["size"] - data_bytes
    expected_tail = 3 if trailing else 0
    dropped = not original and trailing and tail_bytes == 0
    if (record["bitsize"] - sizes["bitsize"] != 8 * data_bytes
            or record["xdata_size"] - sizes["xdata_size"] != data_bytes
            or (tail_bytes != expected_tail and not dropped)):
        raise ValueError(f"incorrect XRECORD data/handle stream lengths in {path}")
    expected = mode
    if dropped:
        expected = "tagged" if tagged else "none"
    subprocess.run([writer, str(path), "--read-record", expected], check=True, timeout=30)
    return dropped


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda-converter", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-object-nulls-") as directory:
        source, target = (Path(directory) / folder for folder in ("in", "out"))
        source.mkdir()
        target.mkdir()
        subprocess.run([args.writer, str(source / "objects.dwg")], check=True, timeout=30)
        subprocess.run([args.writer, str(source / "graph.dwg"), "--graph"], check=True, timeout=30)
        graph = source / "graph.dwg"
        before = graph.read_bytes()
        subprocess.run([args.writer, str(graph), "--check-spatial-refusal"], check=True, timeout=30)
        if graph.read_bytes() != before:
            raise ValueError("unsupported spatial index replaced the destination")
        handles = {p.name: check(p, args.dwgread, b"AC1015") for p in
                   (source / "objects.dwg", source / "graph.dwg")}
        cases = {}
        for version in ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
            for slot in (("present",) if version == "AC1015" else ("present", "missing")):
                kinds = ("entry", "lights", "index", "settings")
                if version in ("AC1015", "AC1018"):
                    kinds += ("material",)
                for kind in kinds:
                    name = f"{kind}-{version}-{slot}.dwg"
                    cases[name] = (kind, version, slot, None)
                    subprocess.run([args.writer, str(source / name), "--write-" + kind, version, slot],
                                   check=True, timeout=30)
                for mode in ("none", "tagged", "tail", "both"):
                    name = f"record-{version}-{slot}-{mode}.dwg"
                    cases[name] = ("record", version, slot, mode)
                    subprocess.run([args.writer, str(source / name), "--write-record", version, slot, mode],
                                   check=True, timeout=30)
        subprocess.run([args.oda_converter, str(source), str(target), "ACAD2018",
                        "DWG", "0", "0", "*.dwg"], check=True, capture_output=True, timeout=120)
        dxf = Path(directory) / "dxf"
        dxf.mkdir()
        subprocess.run([args.oda_converter, str(source), str(dxf), "ACAD2018",
                        "DXF", "0", "0", "lights-*.dwg"], check=True, capture_output=True, timeout=120)
        for name in (*handles, *cases):
            if (target / (name + ".err")).exists() or not (target / name).is_file():
                raise ValueError(f"ODA rejected {name}")
        for name, handle in handles.items():
            if check(target / name, args.dwgread, b"AC1032") != handle:
                raise ValueError(f"ODA changed the layer handle in {name}")
        for folder in (source, target):
            record_sizes = {}
            for name, (kind, version, slot, mode) in cases.items():
                path = folder / name
                magic = version.encode("ascii") if folder == source else b"AC1032"
                objects = read_objects(path, args.dwgread, magic)
                root, = [o for o in objects if o.get("object") == "DICTIONARY"
                         and o["handle"][-1] == 12]
                if kind == "index":
                    ids, = [o for o in objects if o.get("object") == "IDBUFFER"]
                    record, = [o for o in objects if o.get("object") == "LAYER_INDEX"]
                    line, = [o for o in objects if o.get("entity") == "LINE"]
                    member, = ids["obj_ids"]
                    entry, = record["entries"]
                    if (ids["handle"][-1] != 784 or root["items"]["Members"][-1] != 784
                            or record["handle"][-1] != 800 or root["items"]["Layers"][-1] != 800
                            or any(o["ownerhandle"][-1] != 12 for o in (ids, record))
                            or ids["unknown"] != 0 or member[0] != 4 or member[-1] != 768
                            or line["handle"][-1] != 768 or line["end"] != [1, 2, 3]
                            or record["last_updated"] != [100, 200] or entry["name"] != "0"
                            or entry["numlayers"] != 1 or entry["handle"][-1] != 784
                            or entry["handle"][0] != (5 if folder == source else 3)
                            or ids.get("is_xdic_missing") != record.get("is_xdic_missing")):
                        raise ValueError(f"incorrect LAYER_INDEX or IDBUFFER graph in {name}")
                    clip, = [o for o in objects if o.get("object") == "SPATIAL_FILTER"]
                    matrix = [1, 0, 0, 1.25, 0, 1, 0, 0, 0, 0, 1, 0]
                    if (root["items"]["Boundary"][-1] != 848 or clip["handle"][-1] != 848
                            or clip["ownerhandle"][-1] != 12 or clip["origin"] != [10, 20, 30]
                            or clip["clip_verts"] != [[0, 0], [4, 0], [2, 2]] or clip["extrusion"] != [0, 0, 1]
                            or not (clip["display_boundary_on"] == clip["front_clip_on"] == clip["back_clip_on"] == 1)
                            or clip["front_clip_z"] != 5 or clip["back_clip_z"] != -7
                            or clip["transform"] != matrix or clip["inverse_transform"] != matrix[:3] + [-1.25] + matrix[4:]
                            or (folder == source and clip.get("is_xdic_missing") != ids.get("is_xdic_missing"))):
                        raise ValueError(f"incorrect clipping boundary or transform in {name}")
                    geo, = [o for o in objects if o.get("object") == "GEODATA"]
                    if (root["items"]["Geo"][-1] != 864 or geo["handle"][-1] != 864
                            or geo["ownerhandle"][-1] != 12 or geo["host_block"] != [4, 1, 23, 23]
                            or geo["class_version"] != (1 if folder == source else 3) or geo["coord_type"] != 1
                            or (folder == source and geo.get("is_xdic_missing") != ids.get("is_xdic_missing"))):
                        raise ValueError(f"incorrect GEODATA revision or links in {name}")
                    # LibreDWG 0.15 interprets revision 1 as revision 2 geometry
                    # in R2010+ containers. Require library source readback below
                    # and independently check every ODA resave (revision 3).
                    if folder == target or version in ("AC1015", "AC1018", "AC1021"):
                        if (geo["design_pt"] != [100, 200, 300] or geo["ref_pt"] != [10, 20, 30]
                                or geo["units_value_horiz"] != 2 or geo["unit_scale_horiz"] != 1.5
                                or geo["coord_system_def"] != "LOCAL_COORD_SYS" or geo["observation_coverage_tag"] != "AREA"):
                            raise ValueError(f"incorrect GEODATA coordinates, tags or units in {name}")
                    for ref, filename in enumerate(("DOCUMENT.pdf", "SCENE.dgn", "MODEL.dwf"), start=880):
                        kind = filename[-3:].upper() + "DEFINITION"
                        item, = [o for o in objects if o.get("object") == kind]
                        if (root["items"][filename][-1] != ref or item["handle"][-1] != ref
                                or item["ownerhandle"][-1] != 12 or item["filename"] != filename
                                or item["name"] != ("1" if ref == 880 else "Floor One")
                                or (folder == source and item.get("is_xdic_missing") != ids.get("is_xdic_missing"))):
                            raise ValueError(f"incorrect {kind} reference, filename or sheet in {name}")
                    # Earlier drawing versions may be promoted to proxies. Validate
                    # their envelope separately from the library's typed field checks.
                    models = 0
                    for i, key in enumerate(("Cloud0", "Cloud1", "Cloud2", "Cloud3", "Navis", "Colors")):
                        ref = 0x380 + i
                        item, = [o for o in objects if o["handle"][-1] == ref]
                        if (root["items"][key][-1] != ref or item["ownerhandle"][-1] != 12
                                or (folder == source and item.get("is_xdic_missing") != ids.get("is_xdic_missing"))):
                            raise ValueError(f"incorrect {key} reference in {name}")
                        if item.get("object") == "PROXY_OBJECT":
                            if (folder == source or version == "AC1032" or key == "Navis"
                                    or item["class_id"] != 535 + i or not item["data_numbits"] or not item["data"]):
                                raise ValueError(f"incorrect {key} proxy in {name}")
                        else:
                            models |= 1 << i
                    # ODA consumes the spatial index but omits it on resave. Require
                    # source fields, and validate any retained reference on output.
                    indexes = [o for o in objects if o.get("object") == "SPATIAL_INDEX"]
                    if folder == source or indexes or "Location" in root["items"]:
                        spatial, = indexes
                        if (spatial["handle"][-1] != 832 or root["items"]["Location"][-1] != 832
                                or spatial["ownerhandle"][-1] != 12 or spatial["last_updated"] != [300, 400]
                                or (folder == source and spatial.get("is_xdic_missing") != ids.get("is_xdic_missing"))):
                            raise ValueError(f"incorrect SPATIAL_INDEX graph in {name}")
                        if "maxx_minx" in spatial:
                            if (any(spatial[f"max{axis}_min{axis}"] != [0, 0] for axis in "xyz")
                                    or spatial.get("tree_data") or spatial.get("hdls") or spatial.get("binary_data")):
                                raise ValueError(f"nonempty spatial index in {name}")
                        elif any(spatial[f"num{i}"] for i in range(1, 7)) or spatial["bindata_size"]:
                            raise ValueError(f"incorrect spatial index bounds or tree in {name}")
                    subprocess.run([args.writer, str(path), "--read-index", magic.decode(),
                                    str(len(indexes)), str(models)], check=True, timeout=30)
                elif kind == "settings":
                    parent, = [o for o in objects if o.get("object") == "DICTIONARY" and o["handle"][-1] == 256]
                    check_settings(objects, root, parent, magic, folder == source, slot)
                elif kind == "record":
                    sizes = record_sizes.setdefault((version, slot), {})
                    if check_record(objects, root, path, mode, folder == source, sizes, args.writer):
                        print(f"ODA resave dropped the untagged XRECORD reference in {name}")
                elif kind == "lights":
                    record, = [o for o in objects if o.get("object") == "LIGHTLIST"]
                    if (record["handle"][-1] != 784 or root["items"]["Lights"][-1] != 784
                            or record["ownerhandle"][-1] != 12 or record["class_version"] != 1):
                        raise ValueError(f"wrong LIGHTLIST identity or owner in {name}")
                    empty = version in ("AC1015", "AC1018")
                    if folder == source:
                        check_light_dxf((dxf / name).with_suffix(".dxf"), empty)
                    if not empty:
                        light, = [o for o in objects if o.get("entity") == "LIGHT"]
                        if (light["handle"][-1] != 768 or light["name"] != "Desk"
                                or light["intensity"] != 2.5):
                            raise ValueError(f"missing LIGHT target in {name}")
                    # LibreDWG 0.15 reports null for the inline handle even on ODA files.
                    mode = "--read-empty-list" if empty else "--read-light-list"
                    subprocess.run([args.writer, str(path), mode], check=True, timeout=30)
                elif kind == "material":
                    record, = [o for o in objects if o.get("object") == "MATERIAL"
                               and o["handle"][-1] == 536]
                    check_material(record, root)
                else:
                    record, = [o for o in objects if o.get("object") == "RENDERENTRY"]
                    check_entry(record, root)
                    subprocess.run([args.writer, str(path), "--read-root-entry"], check=True, timeout=30)
                if (folder == source and version != "AC1015"
                        and record["is_xdic_missing"] != int(slot == "missing")):
                    raise ValueError(f"incorrect extension dictionary flag in {name}")
            subprocess.run([args.writer, str(folder / "graph.dwg"), "--read-entry"],
                           check=True, timeout=30)


if __name__ == "__main__":
    main()
