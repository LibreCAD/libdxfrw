#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check generated basic geometry DWG files with independent field values."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import tempfile

from dwg_basic_geometry_witness import KINDS, compare, libredwg_geometry, native_geometry

VERSIONS = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
COUNTS = dict.fromkeys("LPCAERXSF", 2)
GRAPH_TYPES = ("ELLIPSE", "RAY", "XLINE", "SOLID", "3DFACE", "LINE", "POINT", "CIRCLE", "ARC") * 2
EXPECTED = {
    "E": [(1, 2, 3, 2, 0, 0, 0, 1, 0, 0.25, 0.375, 2.25), (-1, -2, 0, 4, 0, 0, 0, 0, 1, 0.5, 0, 6.283185307179586)],
    "R": [(4, 5, 6, 1, 2, 3), (-2, -3, 0, 0, 1, 0)],
    "X": [(4, 5, 6, 1, 2, 3), (-2, -3, 0, 0, 1, 0)],
    "S": [(1, 2, 3, 4, 2, 3, 1, 5, 3, 4, 5, 3, 0.5, 0, 1, 0), (-1, -2, 0, -3, -4, 0, -5, -6, 0, -7, -8, 0, 0, 0, 0, 1)],
    "F": [(1, 2, 3, 4, 2, 3, 1, 5, 3, 4, 5, 3, 5), (-1, -2, 0, -3, -4, 0, -5, -6, 0, -7, -8, 0, 0)],
    "L": [(1, 2, 3, 4, 5, 6, 0.5, 0, 1, 0), (-1, -2, 0, 3, 4, 0, 0, 0, 0, 1)],
    "P": [(11, 12, 13, 0.75, 1, 0, 0, 0.375), (-11, -12, 0, 0, 0, 0, 1, 0)],
    "C": [(21, 22, 23, 4.5, 1.25, 0, 1, 0), (-21, -22, 0, 2.5, 0, 0, 0, 1)],
    "A": [(31, 32, 33, 5.5, 1.5, 1, 0, 0, 0.375, 2.25),
          (-31, -32, 0, 3.5, 0, 0, 0, 1, 0, 1.25)],
}


def check_basic_graph_records(records, legacy=False, planned=False):
    """Check the physical model-space and layer graph without a repair pass."""
    def ref(value, code=None):
        if not isinstance(value, list) or len(value) < 3 or (code is not None and value[0] != code):
            raise ValueError(f"invalid handle reference {value}")
        return value[-1]

    handles = [ref(row["handle"]) for row in records if "handle" in row]
    if 0 in handles or len(handles) != len(set(handles)):
        raise ValueError("duplicate or null object identity")
    blocks = [row for row in records if row.get("object") == "BLOCK_HEADER"]
    if len(blocks) != 2 or {row["name"] for row in blocks} != {"*Model_Space", "*Paper_Space"}:
        raise ValueError("unexpected block headers")
    model, = [row for row in blocks if row["name"] == "*Model_Space"]
    paper, = [row for row in blocks if row["name"] == "*Paper_Space"]
    layer, = [row for row in records if row.get("object") == "LAYER" and row.get("name") == "0"]
    layer_handle = ref(layer["handle"])
    layer_control, = [row for row in records if row.get("object") == "LAYER_CONTROL"]
    if (ref(layer["ownerhandle"], 4) != ref(layer_control["handle"])
            or [ref(item, 2) for item in layer_control["entries"]] != [layer_handle]):
        raise ValueError("layer table ownership mismatch")
    entities = [row for row in records if row.get("entity") not in (None, "BLOCK", "ENDBLK")]
    if tuple(row["entity"] for row in entities) != GRAPH_TYPES:
        raise ValueError("entity type or callback order changed")
    members = [ref(row["handle"]) for row in entities]
    if planned and members != [0x100 * (i + 1) for i in range(len(GRAPH_TYPES))]:
        raise ValueError("planned entity identities changed")
    for row in entities:
        if row.get("entmode") != 2 or ref(row["layer"], 5) != layer_handle:
            raise ValueError("entity space or layer mismatch")
    if legacy:
        if (ref(model["first_entity"], 4), ref(model["last_entity"], 4)) != (members[0], members[-1]):
            raise ValueError("legacy model boundaries changed")
        if ref(paper["first_entity"], 4) or ref(paper["last_entity"], 4):
            raise ValueError("unexpected legacy paper members")
        for index, row in enumerate(entities):
            if row.get("nolinks") == 1:
                # Omitted links use adjacent identities inside the block bounds.
                if ((index and members[index - 1] != members[index] - 1)
                        or (index + 1 < len(members) and members[index + 1] != members[index] + 1)):
                    raise ValueError("invalid implicit legacy neighbors")
            elif row.get("nolinks") == 0:
                expected = (members[index - 1] if index else 0,
                            members[index + 1] if index + 1 < len(members) else 0)
                if (ref(row["prev_entity"], 4), ref(row["next_entity"], 4)) != expected:
                    raise ValueError("legacy neighbor links changed")
            else:
                raise ValueError("invalid legacy link flag")
    elif ([ref(item, 3) for item in model["entities"]] != members
          or paper.get("entities", [])):
        raise ValueError("modern block membership changed")
    return tuple(members), layer_handle


def check_basic_graph(reader, path, legacy=False, planned=False):
    records = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    return check_basic_graph_records(records, legacy, planned)


def check_graph_rejections(reader, path, legacy):
    """Prove that graph corruption is detected in the decoded records."""
    records = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    check_basic_graph_records(records, legacy=legacy, planned=legacy)
    cases = ("identity", "space", "layer", "neighbor" if legacy else "membership")
    for case in cases:
        changed = copy.deepcopy(records)
        entities = [row for row in changed if row.get("entity") not in (None, "BLOCK", "ENDBLK")]
        model, = [row for row in changed if row.get("object") == "BLOCK_HEADER"
                  and row["name"] == "*Model_Space"]
        if case == "identity":
            entities[0]["handle"] = entities[1]["handle"]
        elif case == "space":
            entities[0]["entmode"] = 1
        elif case == "layer":
            entities[0]["layer"][0] = 4
        elif case == "neighbor":
            entities[0]["next_entity"] = entities[0]["prev_entity"]
        else:
            model["entities"] = model["entities"][1:]
        try:
            check_basic_graph_records(changed, legacy=legacy, planned=legacy)
        except ValueError:
            continue
        raise ValueError(f"graph check accepted corrupted {case}")


def check_named_graph_records(records, legacy=False, model_only=False):
    """Check ownership and named layers in the selected graph profile."""
    def ref(value, role=None):
        if not isinstance(value, list) or len(value) < 3 or (role is not None and value[0] != role):
            raise ValueError(f"invalid named-graph reference {value}")
        return value[-1]

    by_handle = {ref(row["handle"]): row for row in records if "handle" in row}
    if 0 in by_handle or len(by_handle) != sum("handle" in row for row in records):
        raise ValueError("duplicate or null named-graph identity")
    layers = {row["name"]: row for row in records if row.get("object") == "LAYER"}
    blocks = {row["name"]: row for row in records if row.get("object") == "BLOCK_HEADER"}
    control, = [row for row in records if row.get("object") == "LAYER_CONTROL"]
    expected_blocks = {"*Model_Space", "*Paper_Space"}
    if not legacy and not model_only:
        expected_blocks.add("GEOMETRY")
    if set(layers) != {"0", "GEOM_A", "GEOM_B"} or set(blocks) != expected_blocks:
        raise ValueError("named-graph layer or block set changed")
    layer_handles = {name: ref(row["handle"]) for name, row in layers.items()}
    if [ref(item, 2) for item in control["entries"]] != list(layer_handles.values()):
        raise ValueError("named layer control membership changed")
    for row in layers.values():
        if ref(row["ownerhandle"], 4) != ref(control["handle"]) or ref(row["xref"], 5):
            raise ValueError("named layer ownership or xref changed")
        for field, kind in (("plotstyle", "PLACEHOLDER"), ("material", "MATERIAL"), ("ltype", "LTYPE")):
            if field not in row:
                continue
            target = ref(row[field], 5)
            # ODA may bind previously null defaults during resave.
            if target and by_handle.get(target, {}).get("object") != kind:
                raise ValueError(f"named layer {field} has an invalid target")

    seen = set()
    snapshot = []
    spaces = [("*Model_Space", 2), ("*Paper_Space", 1), ("GEOMETRY", 0)]
    if legacy or model_only:
        spaces = spaces[:2]
    for name, mode in spaces:
        block = blocks[name]
        owner = ref(block["handle"])
        if legacy and mode == 2:
            members = [ref(row["handle"]) for row in records if row.get("entity") in GRAPH_TYPES]
            if (ref(block["first_entity"], 4), ref(block["last_entity"], 4)) != (members[0], members[-1]):
                raise ValueError("legacy named model boundaries changed")
            for index, handle in enumerate(members):
                row = by_handle[handle]
                expected = (members[index - 1] if index else 0,
                            members[index + 1] if index + 1 < len(members) else 0)
                if row.get("nolinks") != 0 or (ref(row["prev_entity"], 4), ref(row["next_entity"], 4)) != expected:
                    raise ValueError("legacy named model links changed")
        elif legacy:
            if ref(block["first_entity"], 4) or ref(block["last_entity"], 4):
                raise ValueError("legacy named paper boundaries changed")
            snapshot.append((name, owner, ()))
            continue
        else:
            members = [ref(item, 3) for item in block.get("entities", [])]
        expected_types = () if model_only and mode == 1 else GRAPH_TYPES
        if len(members) != len(expected_types) or any(h in seen for h in members):
            raise ValueError(f"duplicate or missing {name} members")
        seen.update(members)
        for index, (handle, kind) in enumerate(zip(members, expected_types)):
            row = by_handle[handle]
            layer = layer_handles["GEOM_A" if index < 9 else "GEOM_B"]
            if row.get("entity") != kind or row.get("entmode") != mode or ref(row["layer"], 5) != layer:
                raise ValueError(f"wrong type, space or layer for {name} member {index}")
            if mode == 0 and ref(row["ownerhandle"], 4) != owner:
                raise ValueError(f"wrong owner for {name} member {index}")
        snapshot.append((name, owner, tuple(members)))
    actual = {ref(row["handle"]) for row in records if row.get("entity") not in (None, "BLOCK", "ENDBLK")}
    if seen != actual:
        raise ValueError("unclaimed named-graph entities")
    return tuple(snapshot), tuple(sorted(layer_handles.items()))


def check_named_graph(reader, path, negative_controls=False, legacy=False, model_only=False):
    records = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    snapshot = check_named_graph_records(records, legacy=legacy, model_only=model_only)
    if negative_controls:
        for case in ("owner", "layer", "membership"):
            changed = copy.deepcopy(records)
            name = "*Model_Space" if legacy else "GEOMETRY"
            block, = [row for row in changed if row.get("object") == "BLOCK_HEADER" and row["name"] == name]
            member_handle = block["first_entity"][-1] if legacy else block["entities"][0][-1]
            member = next(row for row in changed if row.get("handle", [None])[-1] == member_handle)
            if case == "owner":
                if legacy:
                    member["entmode"] = 1
                else:
                    member["ownerhandle"] = [4, 0, 0, 0]
            elif case == "layer":
                member["layer"] = [5, 0, 0, 0]
            else:
                if legacy:
                    block["first_entity"] = [4, 0, 0, 0]
                else:
                    block["entities"] = block["entities"][1:]
            try:
                check_named_graph_records(changed, legacy=legacy, model_only=model_only)
            except ValueError:
                continue
            raise ValueError(f"named graph check accepted corrupted {case}")
    return snapshot


def check_named_geometry(reader, path, spaces=3):
    compare(libredwg_geometry(reader, path), {kind: values * spaces for kind, values in EXPECTED.items()},
            str(path), dict.fromkeys(KINDS.values(), 2 * spaces))


def check_legacy_block_graph_records(records, resaved=False, paper=False):
    """Verify the planned model, named block and attributed INSERT as a graph."""
    def ref(value, role=None):
        if not isinstance(value, list) or len(value) < 3 or (role is not None and value[0] != role):
            raise ValueError(f"invalid block-graph reference {value}")
        return value[-1]

    by_handle = {ref(row["handle"]): row for row in records if "handle" in row}
    if 0 in by_handle or len(by_handle) != sum("handle" in row for row in records):
        raise ValueError("duplicate or null block-graph identity")
    blocks = {row["name"]: row for row in records if row.get("object") == "BLOCK_HEADER"}
    layers = {row["name"]: ref(row["handle"]) for row in records if row.get("object") == "LAYER"}
    if (sum(row.get("object") == "BLOCK_HEADER" for row in records) != 3
            or sum(row.get("object") == "LAYER" for row in records) != 3
            or set(blocks) != {"*Model_Space", "*Paper_Space", "GEOMETRY"}
            or set(layers) != {"0", "GEOM_A", "GEOM_B"}):
        raise ValueError("block-graph table membership changed")
    control, = [row for row in records if row.get("object") == "LAYER_CONTROL"]
    if [ref(item, 2) for item in control["entries"]] != list(layers.values()):
        raise ValueError("block-graph layer control changed")
    for handle in layers.values():
        if ref(by_handle[handle]["ownerhandle"], 4) != ref(control["handle"]):
            raise ValueError("block-graph layer owner changed")

    def members(block):
        if resaved:
            return [ref(item, 3) for item in block.get("entities", [])]
        first, last = ref(block["first_entity"], 4), ref(block["last_entity"], 4)
        result, previous, current = [], 0, first
        while current:
            if current in result or current not in by_handle:
                raise ValueError("cyclic or missing legacy block member")
            row = by_handle[current]
            if row.get("nolinks") != 0 or ref(row["prev_entity"], 4) != previous:
                raise ValueError("legacy block neighbor changed")
            result.append(current)
            previous, current = current, ref(row["next_entity"], 4)
        if previous != last:
            raise ValueError("legacy block boundary changed")
        return result

    expected_model = [0x100 * (i + 1) for i in range(len(GRAPH_TYPES))] + [0x3000]
    expected_block = [handle + 0x3F00 for handle in expected_model[:-1]] + [0x5200, 0x5300]
    expected_paper = [handle + 0x6000 for handle in expected_block] if paper else []
    model_block, paper_block, block = (blocks[name] for name in ("*Model_Space", "*Paper_Space", "GEOMETRY"))
    if members(model_block) != expected_model or members(paper_block) != expected_paper or members(block) != expected_block:
        raise ValueError("block-graph ordered membership changed")
    for handles, mode, owner in ((expected_model[:-1], 2, None), (expected_block, 0, ref(block["handle"])),
                                 (expected_paper, 1, None)):
        for index, (handle, kind) in enumerate(zip(handles, GRAPH_TYPES)):
            row = by_handle[handle]
            layer = layers["GEOM_A" if index < 9 else "GEOM_B"]
            if row.get("entity") != kind or row.get("entmode") != mode or ref(row["layer"], 5) != layer:
                raise ValueError("block-graph geometry type, space or layer changed")
            if owner is not None and ref(row["ownerhandle"], 4) != owner:
                raise ValueError("block-graph geometry owner changed")
    styles = {row["name"]: ref(row["handle"]) for row in records if row.get("object") == "STYLE"}
    if "CHAIN_STYLE" not in styles or styles["CHAIN_STYLE"] == styles.get("STANDARD"):
        raise ValueError("block-graph text style missing")
    text_fields = (
            (0x5200, "TEXT", "GEOM_A", "text_value", "single", "ins_pt", [1, 2], "height", 2.5),
            (0x5300, "MTEXT", "GEOM_B", "text", r"first\Psecond", "ins_pt", [4, 5, 0], "text_height", 3.0))
    for offset, mode in ((0, 0), (0x6000, 1)) if expected_paper else ((0, 0),):
        for handle, kind, layer, field, value, point_field, point, height_field, height in text_fields:
            row = by_handle[handle + offset]
            if (row.get("entity") != kind or row.get("entmode") != mode or row.get(field) != value
                    or row.get(point_field) != point or row.get(height_field) != height
                    or (mode == 0 and ref(row["ownerhandle"], 4) != ref(block["handle"]))
                    or ref(row["layer"], 5) != layers[layer] or ref(row["style"]) != styles["CHAIN_STYLE"]):
                raise ValueError("block-graph text, style, layer or owner changed")
    insert, attr, seqend = (by_handle[handle] for handle in (0x3000, 0x3010, 0x3011))
    if (insert.get("entity") != "INSERT" or insert.get("entmode") != 2
            or ref(insert["block_header"], 5) != ref(block["handle"])
            or ref(insert["seqend"], 3) != 0x3011
            or attr.get("entity") != "ATTRIB" or attr.get("tag") != "FIRST" or attr.get("text_value") != "ONE"
            or seqend.get("entity") != "SEQEND"
            or ref(attr["ownerhandle"], 4) != 0x3000 or ref(seqend["ownerhandle"], 4) != 0x3000):
        raise ValueError("block-graph INSERT ownership changed")
    if resaved:
        if [ref(item, 3) for item in insert["attribs"]] != [0x3010]:
            raise ValueError("resaved attribute membership changed")
    elif (ref(insert["first_attrib"], 4), ref(insert["last_attrib"], 4)) != (0x3010, 0x3010):
        raise ValueError("legacy attribute boundaries changed")
    actual = {ref(row["handle"]) for row in records if row.get("entity") not in (None, "BLOCK", "ENDBLK")}
    if actual != set(expected_model + expected_block + expected_paper + [0x3010, 0x3011]):
        raise ValueError("unclaimed block-graph entities")
    return tuple(expected_model), tuple(expected_block), tuple(expected_paper), tuple(sorted(layers.items())), ref(block["handle"])


def check_legacy_block_graph(reader, path, resaved=False, negative_controls=False, paper=False):
    records = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    snapshot = check_legacy_block_graph_records(records, resaved, paper)
    if negative_controls:
        cases = [(0x4000, "ownerhandle"), (0x4000, "layer"),
                 (0x3010, "ownerhandle"), (0x3000, "block_header"),
                 (0x5200, "style"), (0x5300, "ownerhandle")]
        if not resaved:
            cases.append((0x4000, "next_entity"))
        if paper:
            cases.extend(((0xA000, "layer"), (0xB200, "style")))
            if not resaved:
                cases.append((0xA000, "next_entity"))
        for handle, field in cases:
            changed = copy.deepcopy(records)
            row = next(row for row in changed if row.get("handle", [None])[-1] == handle)
            row[field] = [row[field][0], 0, 0, 0]
            try:
                check_legacy_block_graph_records(changed, resaved, paper)
            except ValueError:
                continue
            raise ValueError(f"block-graph checker accepted corrupted {field}")
    return snapshot


def check_legacy_links(reader, path):
    """Check the same physical identities before and after native resaves."""
    if path.with_suffix(".dwg.err").exists():
        raise ValueError(f"native resave reported an error in {path}")
    records = json.loads(subprocess.check_output(
        [reader, "-O", "JSON", str(path)], stderr=subprocess.PIPE, timeout=60))["OBJECTS"]
    block, = [o for o in records if o.get("object") == "BLOCK_HEADER" and o["name"] == "*Model_Space"]
    entities = [o for o in records if o.get("entity") not in (None, "BLOCK", "ENDBLK")]
    by_handle = {o["handle"][-1]: o for o in entities}

    def chain(owner, field, handles):
        if "first_" + field in owner:
            if (owner["first_" + field][-1], owner["last_" + field][-1]) != tuple(handles):
                raise ValueError(f"wrong {field} boundaries in {path}")
            for h, prev, nxt in ((handles[0], 0, handles[1]), (handles[1], handles[0], 0)):
                row = by_handle[h]
                if (row["prev_entity"][-1], row["next_entity"][-1]) != (prev, nxt):
                    raise ValueError(f"wrong neighbors at {h:X} in {path}")
        elif [h[-1] for h in owner["entities" if field == "entity" else field]] != handles:
            raise ValueError(f"wrong {field} membership in {path}")

    custom = path.stem == "custom"
    members = [0x201, 0x301] if custom else [0x301, 0x305]
    chain(block, "entity", members)
    expected = set(members)
    if custom:
        if by_handle[0x201]["entity"] not in ("RTEXT", "PROXY_ENTITY"):
            raise ValueError(f"missing RTEXT identity in {path}")
    else:
        parent = by_handle[0x301]
        chain(parent, "vertex", [0x302, 0x303])
        if parent["entity"] != "POLYLINE_2D" or parent["seqend"][-1] != 0x304:
            raise ValueError(f"wrong compound parent in {path}")
        for handle, point in ((0x302, [1, 2, 0]), (0x303, [3, 4, 0]), (0x304, None)):
            row = by_handle[handle]
            if (row["entity"] != ("VERTEX_2D" if point else "SEQEND")
                    or row["ownerhandle"][-1] != 0x301 or row.get("point") != point):
                raise ValueError(f"wrong child at {handle:X} in {path}")
            expected.add(handle)
    line = by_handle[members[-1]]
    if (set(by_handle) != expected or len(entities) != len(expected)
            or line["entity"] != "LINE" or line["start"] != [1, 2, 3] or line["end"] != [4, 5, 6]):
        raise ValueError(f"missing, duplicate or changed entity in {path}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([args.writer, directory], check=True)
        subprocess.run([args.writer, directory, "--legacy-boundaries"], check=True)
        if args.dwgread:
            for name in ("chain", "custom"):
                check_legacy_links(args.dwgread, Path(directory) / (name + ".dwg"))
        for version in VERSIONS:
            path = Path(directory) / (version + ".dwg")
            if path.read_bytes()[:6] != version.encode():
                raise ValueError(f"wrong DWG version: {version}")
            compare(native_geometry(args.reader, path), EXPECTED, version, COUNTS)
            if args.dwgread:
                compare(libredwg_geometry(args.dwgread, path), EXPECTED,
                        version + " LibreDWG", COUNTS)
                check_basic_graph(args.dwgread, path, legacy=version == "AC1015")
        block_legacy = Path(directory) / "block-legacy"
        block_legacy.mkdir()
        subprocess.run([args.writer, str(block_legacy), "--legacy-block-refusals"], check=True)
        subprocess.run([args.writer, str(block_legacy), "--legacy-block-graph"], check=True)
        path = block_legacy / "AC1015.dwg"
        compare(native_geometry(args.reader, path), {kind: values * 2 for kind, values in EXPECTED.items()},
                "AC1015 block libdxfrw", dict.fromkeys(KINDS.values(), 4))
        paper_legacy = Path(directory) / "paper-legacy"
        paper_legacy.mkdir()
        subprocess.run([args.writer, str(paper_legacy), "--legacy-paper-refusals"], check=True)
        subprocess.run([args.writer, str(paper_legacy), "--legacy-paper-graph"], check=True)
        paper_path = paper_legacy / "AC1015.dwg"
        compare(native_geometry(args.reader, paper_path), {kind: values * 3 for kind, values in EXPECTED.items()},
                "AC1015 paper libdxfrw", dict.fromkeys(KINDS.values(), 6))
        if args.dwgread:
            subprocess.run([args.writer, directory, "--legacy-chain"], check=True)
            check_basic_graph(args.dwgread, Path(directory) / "AC1015.dwg", legacy=True, planned=True)
            check_graph_rejections(args.dwgread, Path(directory) / "AC1015.dwg", legacy=True)
            check_graph_rejections(args.dwgread, Path(directory) / "AC1018.dwg", legacy=False)
            named_legacy = Path(directory) / "named-legacy"
            named_legacy.mkdir()
            subprocess.run([args.writer, str(named_legacy), "--legacy-named-graph"], check=True)
            path = named_legacy / "AC1015.dwg"
            check_named_graph(args.dwgread, path, negative_controls=True, legacy=True)
            check_named_geometry(args.dwgread, path, spaces=1)
            path = block_legacy / "AC1015.dwg"
            check_legacy_block_graph(args.dwgread, path, negative_controls=True)
            check_named_geometry(args.dwgread, path, spaces=2)
            check_legacy_block_graph(args.dwgread, paper_path, negative_controls=True, paper=True)
            check_named_geometry(args.dwgread, paper_path, spaces=3)
            named = Path(directory) / "named"
            named.mkdir()
            subprocess.run([args.writer, str(named), "--modern-graph"], check=True)
            for version in VERSIONS[1:]:
                path = named / (version + ".dwg")
                check_named_graph(args.dwgread, path, negative_controls=version == "AC1018")
                check_named_geometry(args.dwgread, path)
    print("Six DWG versions: default and explicit basic geometry match"
          + (" LibreDWG" if args.dwgread else " libdxfrw readback"))


if __name__ == "__main__":
    main()
