#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Independently check attributed INSERTs, ownership and sequence boundaries."""
import argparse
import json
import math
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from insert_profile_oracle import LINE, NAME, profile
from round_geometry_profile_oracle import VERSIONS, common, equal, ref, run


def attributes(i):
    return [("ID" if j == 0 else "NOTE", ("A1" if j == 0 else "first") if i == 0 else "B2",
             (10*i+j+2, 3*i+j+3, 0), 0.5+0.25*(i+j), 15+5*(i+j), "STANDARD")
            for j in range((2, 1, 0)[i])]


def definitions():
    return [(("ID" if i == 0 else "NOTE"), ("DEFAULT" if i == 0 else "memo"),
             ("Identifier" if i == 0 else "Note"), (i+2, i+3, 0),
             0.5+0.25*i, 15+5*i, "STANDARD", (0, 4)[i]) for i in range(2)]


def require(actual, expected, context):
    if not equal(actual, expected):
        raise AssertionError((context, actual, expected))


def callbacks(codec, mode, path, with_definitions=False):
    lines = run(codec, mode, str(path)).splitlines()
    require(lines[0].split(), ["L", *map(str, LINE)], (path, "line"))
    require(lines[1], "B 1 1", (path, "block"))
    inserts, attrs, defs = [], [], []
    for line in lines[2:]:
        tag, *v = line.split()
        if tag == "D" and len(v) == 10:
            defs.append((v[0], v[1], v[2], tuple(map(float, v[3:6])),
                         float(v[6]), float(v[7]), v[8].upper(), int(v[9])))
        elif tag == "I" and len(v) == 21:
            name, v = v[0], v[1:]
            g = (name, tuple(map(float, v[:3])), tuple(map(float, v[3:6])), float(v[6]),
                 (int(v[7]), int(v[8]), float(v[9]), float(v[10])), tuple(map(float, v[11:14])))
            c = (int(v[14]), int(v[15]), float(v[16]), bool(int(v[17])), v[18], v[19])
            inserts.append((g, c))
            attrs.append([])
        elif tag == "A" and len(v) == 8 and attrs:
            attrs[-1].append((v[0], v[1], tuple(map(float, v[2:5])), float(v[5]), float(v[6]), v[7]))
        else:
            raise AssertionError((path, line))
    require(defs, definitions() if with_definitions else [], (path, "definition callbacks"))
    require(inserts, [(profile(i), common(i)) for i in range(3)], (path, "insert callbacks"))
    require(attrs, [attributes(i) for i in range(3)], (path, "attribute callbacks"))


def dxf_source(path, version, mode, with_definitions=False):
    import ezdxf
    doc = ezdxf.new(version)
    block = doc.blocks.new(NAME)
    block.add_line(LINE[:3], LINE[3:])
    if with_definitions:
        for tag, value, prompt, point, height, angle, style, flags in definitions():
            block.add_attdef(tag, point, value, dxfattribs=dict(
                prompt=prompt, height=height, rotation=angle, style=style, flags=flags))
    for i in range(3):
        name, point, scale, angle, grid, normal = profile(i)
        color, weight, ltscale, visible, ltype, layer = common(i)
        ins = doc.modelspace().add_blockref(name, point, dxfattribs=dict(
            layer=layer, color=color, lineweight=weight, ltscale=ltscale, invisible=int(not visible),
            linetype=ltype, xscale=scale[0], yscale=scale[1], zscale=scale[2],
            rotation=math.degrees(angle), extrusion=normal))
        for tag, value, point, height, angle, style in attributes(i):
            ins.add_attrib(tag, value, point, dxfattribs=dict(height=height, rotation=angle, style=style))
    doc.saveas(path, fmt="bin" if mode == "binary" else "asc")


def dxf_inspect(path, version, with_definitions=False):
    import ezdxf
    doc = ezdxf.readfile(path)
    require(doc.dxfversion, version, (path, "version"))
    block = doc.blocks[NAME]
    line, *defs = list(block)
    require(len(defs), 2 if with_definitions else 0, (path, "definition count"))
    require((line.dxftype(), line.dxf.owner, (*line.dxf.start, *line.dxf.end)),
            ("LINE", block.block_record_handle, LINE), (path, "block line"))
    for d, expected in zip(defs, definitions()):
        a = d.dxf
        require((d.dxftype(), a.owner), ("ATTDEF", block.block_record_handle), (path, "definition owner"))
        require((a.tag, a.text, a.prompt, tuple(a.insert), a.height, a.rotation, a.style.upper(), a.flags),
                expected, (path, "definition"))
    space = doc.modelspace()
    inserts = list(space)
    require(len(inserts), 3, (path, "insert count"))
    handles = {line.dxf.handle, *(d.dxf.handle for d in defs)}
    require(len(handles), 1 + len(defs), (path, "unique block handles"))
    def claim(entity, owner, kind):
        d = entity.dxf
        if entity.dxftype() != kind or not d.handle or d.handle in handles or d.owner != owner:
            raise AssertionError((path, kind, d.handle, d.owner, owner))
        handles.add(d.handle)
    for i, ins in enumerate(inserts):
        claim(ins, space.block_record_handle, "INSERT")
        d = ins.dxf
        g = (d.name, tuple(d.insert), (d.xscale, d.yscale, d.zscale), math.radians(d.rotation),
             (d.column_count, d.row_count, d.column_spacing, d.row_spacing), tuple(d.extrusion))
        c = (d.color, d.lineweight, d.ltscale, not bool(d.invisible), d.linetype.upper(), d.layer)
        require((g, c), (profile(i), common(i)), (path, "insert", i))
        require(len(ins.attribs), len(attributes(i)), (path, "attribute count", i))
        for att, expected in zip(ins.attribs, attributes(i)):
            claim(att, d.handle, "ATTRIB")
            a = att.dxf
            require((a.tag, a.text, tuple(a.insert), a.height, a.rotation, a.style.upper()), expected,
                    (path, "attribute", i))
        if ins.attribs:
            claim(ins.seqend, space.block_record_handle, "SEQEND")


def dwg_inspect(reader, path, version, with_definitions=False):
    require(path.read_bytes()[:6], version.encode(), (path, "version"))
    records = json.loads(run(reader, "-O", "JSON", str(path)))["OBJECTS"]
    by_handle = {ref(r["handle"]): r for r in records if r.get("handle")}
    require(len(by_handle), sum(bool(r.get("handle")) for r in records), (path, "unique handles"))
    blocks = {r["name"]: r for r in records if r.get("object") == "BLOCK_HEADER"}
    model, block = blocks["*Model_Space"], blocks[NAME]
    entities = [r for r in records if "entity" in r and r["entity"] not in ("BLOCK", "ENDBLK")]
    lines = [r for r in entities if r["entity"] == "LINE"]
    line, = lines
    require((line["entmode"], ref(line["ownerhandle"]), (*line["start"], *line["end"])),
            (0, ref(block["handle"]), LINE), (path, "block line"))
    inserts = [r for r in entities if r["entity"] == "INSERT"]
    require(len(inserts), 3, (path, "insert count"))
    claimed = {ref(line["handle"])}
    def claim(handle, kind, owner=None):
        if not handle or handle in claimed or handle not in by_handle:
            raise AssertionError((path, "duplicate or missing", handle))
        claimed.add(handle)
        r = by_handle[handle]
        if r.get("entity") != kind or (owner is not None and ref(r["ownerhandle"]) != owner):
            raise AssertionError((path, kind, handle, owner, r))
        if owner is not None:
            require(r["entmode"], 0, (path, kind, "explicit owner"))
        return r
    def chain(owner, field, handles):
        if version == "AC1015":
            if not handles:
                return
            require((ref(owner["first_"+field]), ref(owner["last_"+field])),
                    (handles[0], handles[-1]), (path, field, "endpoints"))
            for prev, h, nxt in zip([0]+handles, handles, handles[1:]+[0]):
                r = by_handle[h]
                actual = (h-1 if prev else 0, h+1 if nxt else 0) if r.get("nolinks") else (
                    ref(r["prev_entity"]), ref(r["next_entity"]))
                require(actual, (prev, nxt), (path, field, h))
        else:
            require([ref(h) for h in owner[field]], handles, (path, field, "membership"))
    defs = [r for r in entities if r["entity"] == "ATTDEF"]
    require(len(defs), 2 if with_definitions else 0, (path, "definition count"))
    chain(block, "entity" if version == "AC1015" else "entities",
          [ref(r["handle"]) for r in [line, *defs]])
    chain(model, "entity" if version == "AC1015" else "entities", [ref(r["handle"]) for r in inserts])
    styles = {ref(r["handle"]): r["name"] for r in records if r.get("object") == "STYLE"}
    layers = {ref(r["handle"]): r["name"] for r in records if r.get("object") == "LAYER"}
    for d, expected in zip(defs, definitions()):
        obj = claim(ref(d["handle"]), "ATTDEF", ref(block["handle"]))
        actual = (obj["tag"], obj["default_value"], obj["prompt"], (*obj["ins_pt"], 0),
                  obj["height"], math.degrees(obj["rotation"]), styles[ref(obj["style"])].upper(),
                  obj["flags"])
        require(actual, expected, (path, "definition"))
    for i, r in enumerate(inserts):
        h = ref(r["handle"])
        claim(h, "INSERT")
        require(r["entmode"], 2, (path, "model-space mode", i))
        require((ref(r["block_header"]), layers[ref(r["layer"])]), (ref(block["handle"]), "0"), (path, "target", i))
        color = r["color"]; color = color["index"] if isinstance(color, dict) else color
        g = (NAME, tuple(r["ins_pt"]), tuple(r["scale"]), r["rotation"],
             (r.get("num_cols", 1), r.get("num_rows", 1), r.get("col_spacing", 0), r.get("row_spacing", 0)),
             tuple(r["extrusion"]))
        require(r["linewt"], (29, 7, 11)[i], (path, "lineweight", i))
        c = (color, (-1, 25, 50)[i], r["ltype_scale"], not bool(r["invisible"]),
             ("BYLAYER", "BYBLOCK", "CONTINUOUS")[r["ltype_flags"]], "0")
        require((g, c), (profile(i), common(i)), (path, "insert fields", i))
        expected = attributes(i)
        require(bool(r["has_attribs"]), bool(expected), (path, "has attributes", i))
        if not expected:
            continue
        if version == "AC1015":
            first, last = ref(r["first_attrib"]), ref(r["last_attrib"])
            children = [first] if first == last else [first, last]
        else:
            children = [ref(a) for a in r["attribs"]]
        require(len(children), len(expected), (path, "child count", i))
        chain(r, "attrib" if version == "AC1015" else "attribs", children)
        for child, a in zip(children, expected):
            obj = claim(child, "ATTRIB", h)
            actual = (obj["tag"], obj["text_value"], (*obj["ins_pt"], 0), obj["height"],
                      math.degrees(obj["rotation"]), styles[ref(obj["style"])].upper())
            require(actual, a, (path, "attribute", i))
        claim(ref(r["seqend"]), "SEQEND", h)
    require(len(claimed), len(entities), (path, "all entities owned"))


def main(with_definitions=False):
    p = argparse.ArgumentParser()
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("--dxf", action="store_true")
    group.add_argument("--dwg", action="store_true")
    p.add_argument("--codec", required=True); p.add_argument("--dwgread"); p.add_argument("--oda")
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        if a.dxf:
            count = 0
            for version, _ in VERSIONS:
                for mode in ("ascii", "binary"):
                    path = root / f"{version}-{mode}.dxf"
                    dxf_source(path, version, mode, with_definitions)
                    dxf_inspect(path, version, with_definitions)
                    callbacks(a.codec, "--read-dxf", path, with_definitions)
                    for outmode in ("ascii", "binary"):
                        out = root / f"out-{outmode}.dxf"
                        run(a.codec, "--project-dxf", version, str(path), str(out), outmode)
                        dxf_inspect(out, version, with_definitions)
                        callbacks(a.codec, "--read-dxf", out, with_definitions)
                        count += 1
            # Prove that the independent checker detects a changed child value.
            import ezdxf
            doc = ezdxf.readfile(path)
            doc.modelspace().query("INSERT")[0].attribs[0].dxf.text = "CORRUPT"
            bad = root / "corrupt.dxf"
            doc.saveas(bad)
            try:
                dxf_inspect(bad, version, with_definitions)
            except AssertionError:
                pass
            else:
                raise AssertionError("attribute corruption escaped the DXF oracle")
            if with_definitions:
                doc = ezdxf.readfile(path)
                doc.blocks[NAME].query("ATTDEF")[0].dxf.prompt = "CORRUPT"
                doc.saveas(bad)
                try:
                    dxf_inspect(bad, version, with_definitions)
                except AssertionError:
                    pass
                else:
                    raise AssertionError("definition corruption escaped the DXF oracle")
            profile_name = "ATTDEF/INSERT" if with_definitions else "attributed INSERT"
            print(f"{count} independent {profile_name} DXF conversions passed")
        else:
            if not (a.dwgread and a.oda): p.error("--dwg requires --dwgread and --oda")
            generated = root / "generated"; generated.mkdir()
            run(a.codec, "--write-dwg", str(generated))
            for version, year in VERSIONS:
                source = generated / (version + ".dwg")
                dwg_inspect(a.dwgread, source, version, with_definitions)
                callbacks(a.codec, "--read-dwg", source, with_definitions)
                incoming, outgoing = root / (version+"-in"), root / (version+"-out")
                incoming.mkdir(); outgoing.mkdir(); (incoming / source.name).write_bytes(source.read_bytes())
                run(a.oda, str(incoming), str(outgoing), f"ACAD{year}", "DWG", "0", "1", "*.dwg")
                out = outgoing / source.name
                if not out.is_file() or out.with_suffix(".dwg.err").exists():
                    raise AssertionError(("ODA refused", version))
                dwg_inspect(a.dwgread, out, version, with_definitions)
                callbacks(a.codec, "--read-dwg", out, with_definitions)
            profile_name = "ATTDEF/INSERT" if with_definitions else "attributed INSERT"
            print(f"6 generated {profile_name} DWGs and 6 ODA resaves passed")

if __name__ == "__main__":
    main()
