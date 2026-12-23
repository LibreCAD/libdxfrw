#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare public dimension callbacks with LibreDWG on pinned ACadSharp drawings."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile


REVISION = "ba961f0b85957d6519b3d192a8b7dbf1655b2c74"
SAMPLES = {
    "AC1014": "d1ec4519be14ac49ecab5ec024ad951271e00261a1851f623a784a97ba6ede73",
    "AC1015": "8ffbdc713f5838cbbb1596a8422e2b607e5c9e79921e852cbb5abee4af76ea4e",
    "AC1018": "7d26f908516ec5fb89cc8054af33aff233b68a7b63208bbc5b7f9f4d9bff9866",
    "AC1021": "70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a",
    "AC1024": "53ecc28e54ff0bbfb022989c47fd1cb16eb07a98825309b66cdf316d900fe4ce",
    "AC1027": "4c63508dd794d5cdfb56c60aded47928999b02619ea8c2ef435a4b74e60d24d6",
    "AC1032": "0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528",
}
KINDS = {
    "linear": ("DIMENSION_LINEAR", 3, {"first": "xline1_pt", "second": "xline2_pt"}),
    "aligned": ("DIMENSION_ALIGNED", 2, {"first": "xline1_pt", "second": "xline2_pt"}),
    "radial": ("DIMENSION_RADIUS", 1, {"chord": "first_arc_pt", "leader": "leader_len"}),
    "diametric": ("DIMENSION_DIAMETER", 1, {"chord": "first_arc_pt", "leader": "leader_len"}),
    "angular": ("DIMENSION_ANG2LN", 1, {"first": "xline1start_pt", "second": "xline1end_pt",
        "third": "xline2start_pt", "arc": "xline2end_pt"}),
    "angular3p": ("DIMENSION_ANG3PT", 1, {"first": "xline1_pt", "second": "xline2_pt",
        "third": "center_pt"}),
    "ordinate": ("DIMENSION_ORDINATE", 2, {"first": "feature_location_pt",
        "second": "leader_endpt", "x_axis": "flag2"}),
}


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, timeout=120).stdout.decode("utf-8", "replace")


def equivalent(actual, expected):
    if isinstance(actual, dict) and isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(equivalent(actual[k], expected[k]) for k in actual)
    if isinstance(actual, list) and isinstance(expected, list):
        return len(actual) == len(expected) and all(equivalent(a, b) for a, b in zip(actual, expected))
    if isinstance(actual, (int, float)) and isinstance(expected, (int, float)):
        return math.isclose(actual, expected, rel_tol=1e-11, abs_tol=1e-10)
    return actual == expected


def model_members(objects, version):
    by_handle = {o["handle"][-1]: o for o in objects if "handle" in o}
    if len(by_handle) != sum("handle" in o for o in objects):
        raise AssertionError((version, "duplicate object handles"))
    model, = [o for o in objects if o.get("object") == "BLOCK_HEADER"
              and o.get("name", "").upper() == "*MODEL_SPACE"]
    if version <= "AC1015":
        current, last = model["first_entity"][-1], model["last_entity"][-1]
        members = set()
        while current not in members and current in by_handle:
            members.add(current)
            if current == last:
                return members, by_handle
            entity = by_handle[current]
            current = current + 1 if entity.get("nolinks") else entity["next_entity"][-1]
        raise AssertionError((version, "broken model-space chain", current, last))
    handles = [ref[-1] for ref in model["entities"]]
    if len(handles) != len(set(handles)) or not all(h in by_handle for h in handles):
        raise AssertionError((version, "invalid model-space membership"))
    return set(handles), by_handle


def inspect(path, version, codec, reader):
    objects = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    members, by_handle = model_members(objects, version)
    styles = {o["handle"][-1]: o["name"] for o in objects if o.get("object") == "DIMSTYLE"}
    dimension_blocks = set()
    for kind, (entity_type, count, fields) in KINDS.items():
        records = [o for o in objects if o.get("entity") == entity_type]
        if len(records) != count or any(o.get("extrusion") != [0, 0, 1] for o in records):
            raise AssertionError((path, kind, "unexpected source profile"))
        rows = [json.loads(line) for line in run(codec, "--inspect", kind, str(path)).splitlines()]
        callbacks = {row["handle"]: row for row in rows}
        handles = {o["handle"][-1] for o in records}
        if len(handles) != count or len(callbacks) != len(rows) or callbacks.keys() != handles:
            raise AssertionError((path, kind, "callback identities", handles, callbacks.keys()))
        for record in records:
            handle = record["handle"][-1]
            block_handle = record["block"][-1]
            block = by_handle.get(block_handle, {})
            layer = by_handle.get(record["layer"][-1], {})
            if (record.get("entmode") != 2 or handle not in members
                    or block_handle in dimension_blocks or block.get("object") != "BLOCK_HEADER"
                    or not block.get("name", "").upper().startswith("*D")
                    or layer.get("object") != "LAYER"):
                raise AssertionError((path, kind, handle, "dimension graph"))
            dimension_blocks.add(block_handle)
            style_ref, block_ref, layer_ref = record["dimstyle"], record["block"], record["layer"]
            expected = {"def": record["def_pt"], "mid": record["text_midpt"] + [record["elevation"]],
                        "style": styles[style_ref[-1]], "text": record.get("user_text", ""),
                        "owner": 0, "layer": layer_ref[-1], "layer_role": layer_ref[0],
                        "layer_name": layer["name"], "style_handle": style_ref[-1],
                        "style_role": style_ref[0], "block_handle": block_ref[-1],
                        "block_role": block_ref[0]}
            expected.update({key: record[field] for key, field in fields.items()})
            for key, value in expected.items():
                if not equivalent(callbacks[handle].get(key), value):
                    raise AssertionError((path, kind, handle, key, callbacks[handle].get(key), value))
    inspect_annotations(path, version, codec, members, by_handle)
    inspect_mleaders(path, version, codec, members, by_handle)
    inspect_mleader_styles(path, version, codec, by_handle)



def inspect_annotations(path, version, codec, members, by_handle):
    rows = [json.loads(line) for line in run(codec, "--inspect-annotations", str(path)).splitlines()]
    records = {h: o for h, o in by_handle.items() if o.get("entity") in ("LEADER", "TOLERANCE")}
    if len(records) != 4 or len(rows) != 4 or {r["handle"] for r in rows} != records.keys():
        raise AssertionError((version, "annotation identities"))
    for row in rows:
        record = records[row["handle"]]
        layer = by_handle[record["layer"][-1]]
        style = by_handle[record["dimstyle"][-1]]
        if (row["handle"] not in members or record.get("entmode") != 2
                or layer.get("object") != "LAYER" or style.get("object") != "DIMSTYLE"):
            raise AssertionError((version, row["handle"], "annotation graph"))
        expected = {"owner": 0, "layer": record["layer"][-1], "layer_role": record["layer"][0],
                    "layer_name": layer["name"].encode().hex(), "style": style["name"].encode().hex()}
        if record["entity"] == "LEADER":
            annotation = by_handle.get(record["associated_annotation"][-1], {})
            if row["kind"] != "leader" or annotation.get("entity") != "MTEXT":
                raise AssertionError((version, row["handle"], "leader annotation"))
            expected.update(annotation=record["associated_annotation"][-1], arrow=record["arrowhead_on"],
                path=record["path_type"], flag=record["annot_type"], hook=record["hookline_dir"],
                hookflag=record["hookline_on"], origin=record["origin"], extrusion=record["extrusion"],
                direction=record["x_direction"], offsetblock=record["inspt_offset"],
                offsettext=record["endptproj"], vertices=record["points"])
        else:
            if row["kind"] != "tolerance":
                raise AssertionError((version, row["handle"], "tolerance type"))
            expected.update(style_handle=record["dimstyle"][-1], style_role=record["dimstyle"][0],
                text=record["text_value"].encode().hex(), insertion=record["ins_pt"],
                direction=record["x_direction"], extrusion=record["extrusion"])
        for key, value in expected.items():
            if not equivalent(row.get(key), value):
                raise AssertionError((version, row["handle"], key, row.get(key), value))


MLEADER_STYLE_FIELDS = {
    "version": "class_version", "content": "content_type", "order": "mleader_order",
    "leader_order": "leader_order", "max_points": "max_points", "first_angle": "first_seg_angle",
    "second_angle": "second_seg_angle", "type": "leader_type", "line_weight": "linewt",
    "landing": "has_landing", "gap": "landing_gap", "dogleg": "has_dogleg",
    "distance": "landing_dist", "arrow_size": "arrow_head_size", "left": "attach_left",
    "right": "attach_right", "angle": "text_angle_type", "alignment": "text_align_type",
    "height": "text_height", "frame": "has_text_frame", "always_left": "text_always_left",
    "align_space": "align_space", "scale_enabled": "use_block_scale", "rotation": "block_rotation",
    "rotation_enabled": "use_block_rotation", "connection": "block_connection", "scale": "scale",
    "changed": "is_changed", "annotative": "is_annotative", "break_size": "break_size",
    "attach_dir": "attach_dir", "top": "attach_top", "bottom": "attach_bottom",
    "block_scale": "block_scale",
}


def inspect_mleader_styles(path, version, codec, by_handle):
    rows = [json.loads(line) for line in run(codec, "--inspect-mleaderstyles", str(path)).splitlines()]
    styles = {h: o for h, o in by_handle.items() if o.get("object") == "MLEADERSTYLE"}
    if len(styles) != 2 or len(rows) != 2 or {r["handle"] for r in rows} != styles.keys():
        raise AssertionError((version, "multileader style identities"))
    for row in rows:
        record = styles[row["handle"]]
        owner = by_handle.get(record["ownerhandle"][-1], {})
        if (row["owner"] != record["ownerhandle"][-1] or owner.get("object") != "DICTIONARY"
                or sum(ref[-1] == row["handle"] for ref in owner["items"].values()) != 1):
            raise AssertionError((version, row["handle"], "multileader style ownership"))
        expected = {key: record[field] for key, field in MLEADER_STYLE_FIELDS.items() if field in record}
        for key, field in (("description", "description"), ("text", "text_default")):
            expected[key] = record[field].encode().hex()
        for key, field in (("line_type", "line_type"), ("arrow", "arrow_head"),
                           ("text_style", "text_style"), ("block", "block")):
            ref = record[field]
            expected[key] = [ref[0], ref[-1]]
        for key, target_type in (("line_type", "LTYPE"), ("text_style", "STYLE"),
                                 ("arrow", "BLOCK_HEADER"), ("block", "BLOCK_HEADER")):
            role, target = expected[key]
            if target and (role != 5 or by_handle.get(target, {}).get("object") != target_type):
                raise AssertionError((version, row["handle"], "style resource", key, target))
        for i, field in enumerate(("line_color", "text_color", "block_color")):
            value, rgb, method, index = row["colors"][i]
            color = record[field]
            if isinstance(color, int):
                if value != color or index != color:
                    raise AssertionError((version, row["handle"], field, row["colors"][i], color))
            else:
                packed = int(color["rgb"], 16)
                if method != packed >> 24 or (method == 0xC2 and rgb != (packed & 0xFFFFFF)):
                    raise AssertionError((version, row["handle"], field, row["colors"][i], color))
        for key, value in expected.items():
            if not equivalent(row.get(key), value):
                raise AssertionError((version, row["handle"], key, row.get(key), value))


MLEADER_FIELDS = {
    "ctx_left": "ctx.text_left",
    "ctx_right": "ctx.text_right",
    "ctx_angle": "ctx.text_angletype",
    "ctx_attachment": "ctx.text_alignment",
    "has_text": "ctx.has_content_txt",
    "line_spacing": "ctx.content.txt.line_spacing_factor",
    "line_spacing_style": "ctx.content.txt.line_spacing_style",
    "alignment": "ctx.content.txt.alignment",
    "flow": "ctx.content.txt.flow",
    "rotation": "ctx.content.txt.rotation",
    "width": "ctx.content.txt.width",
    "text_height": "ctx.content.txt.height",
    "bg_scale": "ctx.content.txt.bg_scale",
    "bg_transparency": "ctx.content.txt.bg_transparency",
    "bg_fill": "ctx.content.txt.is_bg_fill",
    "bg_mask": "ctx.content.txt.is_bg_mask_fill",
    "column_type": "ctx.content.txt.col_type",
    "auto_height": "ctx.content.txt.is_height_auto",
    "column_width": "ctx.content.txt.col_width",
    "column_gutter": "ctx.content.txt.col_gutter",
    "column_reversed": "ctx.content.txt.is_col_flow_reversed",
    "word_break": "ctx.content.txt.word_break",
    "normal_reversed": "ctx.is_normal_reversed",
    "flags": "flags",
    "line_weight": "line_linewt",
    "landing": "has_landing",
    "dogleg": "has_dogleg",
    "landing_dist": "landing_dist",
    "default_arrow": "arrow_size",
    "style_content": "style_content",
    "left": "text_left",
    "right": "text_right",
    "angle": "text_angletype",
    "unknown175": "text_alignment",
    "frame": "has_text_frame",
    "block_rotation": "block_rotation",
    "attachment": "style_attachment",
    "annotative": "is_annotative",
    "negative": "is_neg_textdir",
    "ipe": "ipe_alignment",
    "justification": "justification",
    "entity_scale": "scale_factor",
    "attach_dir": "attach_dir",
    "top": "attach_top",
    "bottom": "attach_bottom",
    "extended": "is_text_extended",
    "base_point": "ctx.base",
    "base_direction": "ctx.base_dir",
    "base_vertical": "ctx.base_vert",
    "normal": "ctx.content.txt.normal",
    "location": "ctx.content.txt.location",
    "direction": "ctx.content.txt.direction",
    "block_scale": "block_scale",
    "column_sizes": "ctx.content.txt.col_sizes",
    "text": "ctx.content.txt.default_text",
    "text_style": "ctx.content.txt.style",
    "line_type": "line_ltype",
    "arrow_handle": "arrow_handle",
    "entity_text_style": "text_style",
    "block_style": "block_style",
    "ctx_top": "ctx.text_top",
    "ctx_bottom": "ctx.text_bottom",
}


def inspect_mleaders(path, version, codec, members, by_handle):
    rows = [json.loads(line) for line in run(codec, "--inspect-mleaders", str(path)).splitlines()]
    records = {h: o for h, o in by_handle.items() if o.get("entity") == "MULTILEADER"}
    if len(records) != 15 or len(rows) != 15 or {r["handle"] for r in rows} != records.keys():
        raise AssertionError((version, "multileader identities"))
    for row in rows:
        record = records[row["handle"]]
        style = by_handle.get(record["mleaderstyle"][-1], {})
        layer = by_handle.get(record["layer"][-1], {})
        if (row["handle"] not in members or record.get("entmode") != 2
                or style.get("object") != "MLEADERSTYLE" or layer.get("object") != "LAYER"):
            raise AssertionError((version, row["handle"], "multileader graph"))
        expected = {"layer": record["layer"][-1], "layer_role": record["layer"][0],
                    "style": record["mleaderstyle"][-1], "style_role": record["mleaderstyle"][0],
                    "scale": record["ctx.scale_factor"], "base": record["ctx.content_base"],
                    "height": record["ctx.text_height"], "arrow": record["ctx.arrow_size"],
                    "gap": record["ctx.landing_gap"]}
        if "class_version" in record:
            expected["version"] = record["class_version"]
        handle_fields = {"text_style", "line_type", "arrow_handle",
                         "entity_text_style", "block_style"}
        for key, source_key in MLEADER_FIELDS.items():
            # LibreDWG omits fields absent in older versions and inactive branches.
            if source_key not in record:
                continue
            value = record[source_key]
            if key == "text":
                value = value.encode().hex()
            elif key in handle_fields:
                value = [value[0], value[-1]]
            expected[key] = value

        def break_pairs(values):
            return [[item["start"], item["end"]] for item in values]

        roots = []
        for root in record["ctx.leaders"]:
            lines = []
            for line in root["lines"]:
                item = {"points": line["points"], "index": line["line_index"],
                        "breaks": break_pairs(line.get("breaks", []))}
                # Override fields are present starting with R2010.
                if "type" in line:
                    item.update(type=line["type"], weight=line["linewt"],
                                arrow=line["arrow_size"], flags=line["flags"],
                                ltype=[line["ltype"][0], line["ltype"][-1]],
                                arrow_handle=[line["arrow_handle"][0], line["arrow_handle"][-1]])
                else:
                    item.update(type=1, weight=0, arrow=0, flags=0,
                                ltype=[0, 0], arrow_handle=[0, 0])
                lines.append(item)
            roots.append({"connection": root.get("lastleaderlinepoint", [0, 0, 0]),
                          "direction": root.get("dogleg_vector", [0, 0, 0]),
                          "valid": root["has_lastleaderlinepoint"], "dogleg": root["has_dogleg"],
                          "attach_dir": root.get("attach_dir", 0),
                          "breaks": break_pairs(root.get("breaks", [])),
                          "index": root["branch_index"], "distance": root.get("dogleg_length", 0),
                          "lines": lines})
        expected["roots"] = roots
        expected["labels"] = [
            {"text": label["label_text"].encode().hex(), "index": label["ui_index"],
             "width": label["width"], "handle": [label["attdef"][0], label["attdef"][-1]]}
            for label in record.get("blocklabels", [])]
        for key, value in expected.items():
            if not equivalent(row.get(key), value):
                raise AssertionError((version, row["handle"], key, row.get(key), value))

def generated_mleader_tail(codec, dwgread):
    # The label handle is deliberately synthetic. This checks wire fields only.
    expected = {"text": b"Test label".hex(), "ctx_top": 9, "ctx_bottom": 10,
                "negative": 1, "ipe": 2, "justification": 3, "entity_scale": 2.5,
                "attach_dir": 1, "top": 7, "bottom": 8,
                "base_point": [1, 2, 3], "location": [4, 5, 6],
                "labels": [{"text": b"Attribute".hex(), "index": 4, "width": 3.5,
                            "handle": [4, 0x123]}]}
    with tempfile.TemporaryDirectory(prefix="libdxfrw-mleader-tail-") as directory:
        run(codec, "--write-mleaders", directory)
        for version in ("AC1024", "AC1027", "AC1032"):
            expected["extended"] = int(version != "AC1024")
            path = str(Path(directory) / (version + ".dwg"))
            rows = [json.loads(line) for line in run(codec, "--inspect-mleaders", path).splitlines()]
            if len(rows) != 1:
                raise AssertionError((version, "generated callback count", len(rows)))
            for key, value in expected.items():
                if not equivalent(rows[0].get(key), value):
                    raise AssertionError((version, "generated", key, rows[0].get(key), value))
            if dwgread:
                records = [r for r in json.loads(run(dwgread, "-O", "JSON", path))["OBJECTS"]
                           if r.get("entity") == "MULTILEADER"]
                if len(records) != 1:
                    raise AssertionError((version, "independent generated count", len(records)))
                record = records[0]
                independent = {"negative": record["is_neg_textdir"], "ipe": record["ipe_alignment"],
                    "justification": record["justification"], "entity_scale": record["scale_factor"],
                    "attach_dir": record["attach_dir"], "top": record["attach_top"],
                    "bottom": record["attach_bottom"], "ctx_top": record["ctx.text_top"],
                    "ctx_bottom": record["ctx.text_bottom"],
                    "base_point": record["ctx.base"], "location": record["ctx.content.txt.location"],
                    "text": record["ctx.content.txt.default_text"].encode().hex(),
                    "labels": [{"text": item["label_text"].encode().hex(), "index": item["ui_index"],
                                "width": item["width"], "handle": [item["attdef"][0], item["attdef"][-1]]}
                               for item in record.get("blocklabels", [])]}
                if version != "AC1024":
                    independent["extended"] = record["is_text_extended"]
                for key, value in independent.items():
                    if not equivalent(value, expected[key]):
                        raise AssertionError((version, "independent generated", key, value, expected[key]))


def check_generated_mleader_graph(codec, dwgread, path, version, style_handle):
    rows = [json.loads(line) for line in run(codec, "--inspect-mleaders", path).splitlines()]
    if len(rows) != 1:
        raise AssertionError((version, "generated graph callback count", len(rows)))
    row = rows[0]
    if (row["style"] != style_handle or row["style_role"] != 5
            or row["text_style"] != [5, 0x13]
            or row["entity_text_style"] != [5, 0x13]
            or row["text"] != b"Graph label".hex()
            or len(row["roots"]) != 1 or len(row["roots"][0]["lines"]) != 1
            or row["roots"][0]["lines"][0]["points"] != [[1, 2, 0], [3, 4, 0]]):
        raise AssertionError((version, "generated graph callback", row))
    if not dwgread:
        return
    objects = json.loads(run(dwgread, "-O", "JSON", path))["OBJECTS"]
    members, by = model_members(objects, version)
    entity, = [r for r in objects if r.get("entity") == "MULTILEADER"]
    nod, = [r for r in objects if r.get("object") == "DICTIONARY"
            and r["handle"][-1] == 0x0C]
    dictionary_ref = nod["items"]["ACAD_MLEADERSTYLE"]
    dictionary = by[dictionary_ref[-1]]
    style_ref = dictionary["items"]["TAIL_STYLE"]
    style = by[style_ref[-1]]
    if (entity["handle"][-1] != row["handle"] or row["handle"] not in members
            or entity["entmode"] != 2 or dictionary["object"] != "DICTIONARY"
            or dictionary_ref[0] != 2 or dictionary["ownerhandle"][0] != 4
            or dictionary["ownerhandle"][-1] != nod["handle"][-1]
            or style_ref[0] != 2 or style["object"] != "MLEADERSTYLE"
            or style["handle"][-1] != style_handle or style["ownerhandle"][0] != 4
            or style["ownerhandle"][-1] != dictionary["handle"][-1]
            or entity["mleaderstyle"][0] != 5
            or entity["mleaderstyle"][-1] != style["handle"][-1]
            or by[entity["layer"][-1]].get("object") != "LAYER"):
        raise AssertionError((version, "generated graph ownership"))
    for ref in (entity["ctx.content.txt.style"], entity["text_style"], style["text_style"]):
        target = by.get(ref[-1], {})
        if ref[0] != 5 or target.get("object") != "STYLE" or target.get("name") != "STANDARD":
            raise AssertionError((version, "generated text style", ref))


def generated_mleader_graph(codec, dwgread):
    with tempfile.TemporaryDirectory(prefix="libdxfrw-mleader-graph-") as directory:
        run(codec, "--write-mleader-graphs", directory)
        for version in ("AC1024", "AC1027", "AC1032"):
            path = str(Path(directory) / (version + ".dwg"))
            replay = str(Path(directory) / (version + "-replay.dwg"))
            check_generated_mleader_graph(codec, dwgread, path, version, 0xA900)
            run(codec, "--replay-mleader-graph", version, path, replay)
            check_generated_mleader_graph(codec, dwgread, replay, version, 0xB900)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus", type=Path,
                        help=f"ACadSharp samples directory at {REVISION}")
    parser.add_argument("--codec", required=True)
    parser.add_argument("--dwgread")
    parser.add_argument("--generated-only", action="store_true")
    args = parser.parse_args()
    if args.generated_only:
        generated_mleader_tail(args.codec, args.dwgread)
        generated_mleader_graph(args.codec, args.dwgread)
        print("Three generated MULTILEADER tail controls passed")
        return
    if not args.corpus or not args.dwgread:
        parser.error("--corpus and --dwgread are required for source comparison")
    for version, digest in SAMPLES.items():
        path = args.corpus / f"sample_{version}.dwg"
        data = path.read_bytes()
        if data[:6] != version.encode() or hashlib.sha256(data).hexdigest() != digest:
            raise AssertionError((path, "source identity"))
        inspect(path, version, args.codec, args.dwgread)
    print(f"{len(SAMPLES)} pinned ACadSharp drawings, {sum(k[1] for k in KINDS.values()) * len(SAMPLES)} dimensions and {4 * len(SAMPLES)} leader/tolerance records and {15 * len(SAMPLES)} multileaders matched")


if __name__ == "__main__":
    main()
