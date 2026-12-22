#!/usr/bin/env python3
"""Check LibreCAD DXF generations against LibreDWG JSON and physical DXF records.

Requires ezdxf 1.4.4. Inputs are three directories of DXFs, plus JSON files
named for the three material-bearing AC1021 source drawings.
"""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path

import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader
from ezdxf.lldxf.tags import group_tags
from ezdxf.lldxf.types import cast_tag_value

NAMES = ("librecad_ordinary_enc_AC1021", "lineweights",
         "plot_screening_and_fill_patterns", "truetype")
# LibreDWG field names and their DXF MATERIAL group codes.
SCALARS = {
    "name": 1, "description": 2, "ambient_color.flag": 70,
    "ambient_color.factor": 40, "diffuse_color.flag": 71,
    "diffuse_color.factor": 41, "specular_color.flag": 76,
    "specular_color.factor": 45, "specular_gloss_factor": 44,
    "opacity_percent": 140, "refraction_index": 145,
    "translucence": 148, "reflectivity": 468,
    "illumination_model": 93, "channel_flags": 94,
}
for prefix, codes in {
    "diffusemap": (42, 72, 3, 73, 74, 75),
    "specularmap": (46, 77, 4, 78, 79, 170),
    "reflectionmap": (48, 171, 6, 172, 173, 174),
    "opacitymap": (141, 175, 7, 176, 177, 178),
    "bumpmap": (143, 179, 8, 270, 271, 272),
    "refractionmap": (146, 273, 9, 274, 275, 276),
}.items():
    for field, code in zip(("blendfactor", "source", "filename", "projection",
                            "tiling", "autotransform"), codes):
        SCALARS[prefix + "." + field] = code
MATRICES = {"diffusemap": 43, "specularmap": 47, "reflectionmap": 49,
            "opacitymap": 142, "bumpmap": 144, "refractionmap": 147}


def records(path):
    with path.open(encoding="utf-8", errors="surrogateescape") as stream:
        return [g for g in group_tags(ascii_tags_loader(stream), splitcode=0) if g]


def values(group, code):
    return [cast_tag_value(code, tag.value) for tag in group if tag.code == code]


def handle(group):
    return int(values(group, 5)[0], 16)


def ref(value):
    return value[-1] if value else 0


def body(group):
    start = next(i for i, tag in enumerate(group)
                 if tag.code == 100 and tag.value == "AcDbMaterial")
    return [(tag.code, cast_tag_value(tag.code, tag.value))
            for tag in group[start + 1:]]


def dictionary(group):
    entries = {}
    pending = None
    for tag in group:
        if tag.code == 3:
            pending = tag.value
        elif tag.code in (350, 360) and pending is not None:
            assert pending not in entries
            entries[pending] = int(tag.value, 16)
            pending = None
    return entries


def verify_material(source, group):
    by_code = defaultdict(list)
    for code, value in body(group):
        by_code[code].append(value)
    checked = 0
    implicit = 0
    for key, code in SCALARS.items():
        if key in source:
            if not by_code[code] and key in {"translucence", "reflectivity", "illumination_model"}:
                assert source[key] == 0, (key, source[key])
                implicit += 1
                continue
            assert by_code[code] and by_code[code][0] == source[key], (key, by_code[code], source[key])
            checked += 1
    for key, code in MATRICES.items():
        if key + ".transmatrix" in source:
            assert by_code[code] == source[key + ".transmatrix"], key
            checked += 16
    return checked, implicit


def verify_stage(path, objects, first):
    groups = records(path)
    mats = [g for g in groups if g[0].value == "MATERIAL"]
    source_mats = [o for o in objects if o.get("object") == "MATERIAL"]
    assert len(mats) == len(source_mats)
    by_name = {values(g, 1)[0]: g for g in mats}
    assert len(by_name) == len(mats)
    dicts = {handle(g): dictionary(g) for g in groups
             if g[0].value == "DICTIONARY" and values(g, 5)}
    checked = implicit = 0
    for source in source_mats:
        group = by_name[source["name"]]
        fields, defaults = verify_material(source, group)
        checked += fields
        implicit += defaults
        owner = int(values(group, 330)[-1], 16)
        assert owner in dicts and dicts[owner][source["name"]] == handle(group)
        assert int(values(group, 330)[0], 16) == owner
        assert ref(source["ownerhandle"]) == ref(source["reactors"][0])
        if first:
            assert handle(group) == ref(source["handle"])
            assert owner == ref(source["ownerhandle"])
    source_sorts = [o for o in objects if o.get("object") == "SORTENTSTABLE"]
    sorts = [g for g in groups if g[0].value == "SORTENTSTABLE"]
    assert len(sorts) == len(source_sorts)
    pairs = 0
    for source, group in zip(source_sorts, sorts):
        entities = [int(v, 16) for v in values(group, 331)]
        keys = [int(v, 16) for v in values(group, 5)[1:]]
        assert len(entities) == len(keys) == len(source["ents"])
        assert list(zip(entities, keys)) == [
            (ref(e), ref(k)) for e, k in zip(source["ents"], source["sort_ents"])]
        block_handle = int(values(group, 330)[-1], 16)
        assert block_handle == ref(source["block_owner"])
        block = next(g for g in groups if g[0].value == "BLOCK_RECORD" and handle(g) == block_handle)
        assert values(block, 360)
        extension = int(values(block, 360)[0], 16)
        assert dicts[extension]["ACAD_SORTENTS"] == handle(group)
        assert int(values(group, 330)[0], 16) == extension
        assert int(values(group, 330)[1], 16) == extension
        pairs += len(keys)
    layers = [g for g in groups if g[0].value == "LAYER"]
    layer_by_name = {values(g, 2)[0]: g for g in layers}
    source_layers = [o for o in objects if o.get("object") == "LAYER"]
    for source in source_layers:
        group = layer_by_name[source["name"]]
        color = source["color"]
        expected = color["index"]
        if expected == 256:
            expected = int(color["rgb"], 16) & 0xff
        if source.get("flag0", 0) & 2:
            expected = -expected
        assert values(group, 62)[0] == expected, (path, source["name"], "layer color")
        plotstyle = ref(source.get("plotstyle"))
        # LibreCAD supplies the standard placeholder for a null source link.
        assert int(values(group, 390)[0], 16) == (plotstyle or 0xF), (
            path, source["name"], values(group, 390), source.get("plotstyle"))
    line_types = {values(g, 2)[0].casefold(): g for g in groups if g[0].value == "LTYPE"}
    canonical = [o for o in objects if o.get("object") == "LTYPE"
                 and o.get("name", "").casefold() in {"bylayer", "byblock", "continuous"}]
    for source in canonical:
        group = line_types[source["name"].casefold()]
        assert values(group, 3)[0] == source["description"]
        assert values(group, 40)[0] == source["pattern_len"]
    doc = ezdxf.readfile(path)
    model = [(e.dxftype(), {k: v for k, v in e.dxfattribs().items()
                           if k not in ("handle", "owner")},
              tuple(e.get_points("xyseb")) if e.dxftype() == "LWPOLYLINE" else None)
             for e in doc.modelspace()]
    audit = doc.audit()
    assert not audit.errors and not audit.fixes, (path, len(audit.errors), len(audit.fixes))
    return {"materials": len(mats), "source_fields_checked": checked, "omitted_source_zero_fields": implicit,
            "sort_pairs": pairs, "source_layers_checked": len(source_layers),
            "canonical_linetypes_checked": len(canonical), "model_entities": len(model),
            "model_types": dict(Counter(e[0] for e in model)),
            "audit_errors": len(audit.errors), "audit_fixes": len(audit.fixes)}, model, [
                body(by_name[k]) for k in sorted(by_name)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--references", type=Path, required=True)
    parser.add_argument("stages", type=Path, nargs="+")
    args = parser.parse_args()
    result = {}
    for name in NAMES:
        objects = json.loads((args.references / (name + ".json")).read_text())["OBJECTS"]
        previous = None
        result[name] = []
        for index, stage in enumerate(args.stages):
            receipt, model, materials = verify_stage(stage / (name + ".dxf"), objects, index == 0)
            if previous is not None:
                assert (model, materials) == previous, (name, index, "generation drift")
            previous = model, materials
            result[name].append(receipt)
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
