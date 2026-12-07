#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Heuristic type-coverage matrix: ODA DWG spec record types x codec operations.

    tools/coverage_report.py [--json OUT] [--markdown OUT] [--compare BASELINE]

Evidence is found by static name scans of the tracked sources, so a cell means
"a route for this type exists", not "interoperability-qualified":

  dwg_decode  class DRW_<cls>::parseDwg exists
  dwg_encode  class DRW_<cls>::encodeDwg exists
  dxf_read    the DXF keyword is quoted in a reader dispatch (libdxfrw.cpp, drw_*.cpp)
  dxf_write   dxfRW::write<wr>( is defined

Rows are ODA 5.4.1 section 20.4 records. `cls`/`wr` default to the title-cased
type name; an alias or "-" (no such route is meaningful) overrides it.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OPS = ("dwg_decode", "dwg_encode", "dxf_read", "dxf_write")

# (ODA ref, name, DXF keywords, DRW class stem(s), dxfRW::write stem(s))
# "-" means the operation does not apply (structural record, no DXF form, ...).
ROWS = [
    ("3", "TEXT", "TEXT", "Text", "Text"), ("4", "ATTRIB", "ATTRIB", "Attrib", "Attrib"),
    ("5", "ATTDEF", "ATTDEF", "Attdef", "Attdef"), ("6", "BLOCK", "BLOCK", "Block", "Block"),
    ("7", "ENDBLK", "ENDBLK", "-", "BlockEnd"), ("8", "SEQEND", "SEQEND", "SeqEnd", "SequenceEnd"),
    ("9", "INSERT", "INSERT", "Insert", "Insert"), ("10", "MINSERT", "MINSERT", "Insert", "Insert"),
    ("11-15", "VERTEX", "VERTEX", "Vertex", "Polyline"),
    ("16-17", "POLYLINE", "POLYLINE", "Polyline", "Polyline"),
    ("18", "ARC", "ARC", "Arc", "Arc"), ("19", "ARC_DIMENSION", "ARC_DIMENSION", "DimArc", "ArcDimension"),
    ("20", "CIRCLE", "CIRCLE", "Circle", "Circle"), ("21", "LINE", "LINE", "Line", "Line"),
    ("23", "DIMENSION_ORDINATE", "DIMENSION", "DimOrdinate", "Dimension"),
    ("24", "DIMENSION_LINEAR", "DIMENSION", "DimLinear|DimAligned", "Dimension"),
    ("25", "DIMENSION_ALIGNED", "DIMENSION", "DimAligned", "Dimension"),
    ("26", "DIMENSION_ANGULAR_3PT", "DIMENSION", "DimAngular3p", "Dimension"),
    ("27", "DIMENSION_ANGULAR_2LINE", "DIMENSION", "DimAngular", "Dimension"),
    ("28", "DIMENSION_RADIUS", "DIMENSION", "DimRadial", "Dimension"),
    ("29", "DIMENSION_DIAMETER", "DIMENSION", "DimDiametric", "Dimension"),
    ("30", "LARGE_RADIAL_DIMENSION", "LARGE_RADIAL_DIMENSION", "DimLargeRadial", "LargeRadialDimension"),
    ("31", "POINT", "POINT", "Point", "Point"), ("33-34", "POLYLINE_PFACE_MESH", "POLYLINE", "Polyline", "Polyline"),
    ("35", "SOLID", "SOLID", "Solid", "Solid"), ("36", "TRACE", "TRACE", "Trace", "Trace"),
    ("37", "SHAPE", "SHAPE", "Shape", "Shape"), ("38", "VIEWPORT", "VIEWPORT", "Viewport", "Viewport"),
    ("39", "ELLIPSE", "ELLIPSE", "Ellipse", "Ellipse"), ("40", "SPLINE", "SPLINE", "Spline", "Spline"),
    ("41", "REGION/3DSOLID/BODY", "REGION", "ModelerGeometry|Surface", "Solid3D|Region|Body|ModelerGeometry"),
    ("42", "RAY", "RAY", "Ray", "Ray"), ("43", "XLINE", "XLINE", "Xline|Ray", "Xline"),
    ("44", "DICTIONARY", "DICTIONARY", "Dictionary", "Dictionary"),
    ("45", "DICTIONARYWDFLT", "ACDBDICTIONARYWDFLT", "DictionaryWithDefault", "DictionaryWithDefault"),
    ("46", "MTEXT", "MTEXT", "MText", "MText"), ("47", "LEADER", "LEADER", "Leader", "Leader"),
    ("48", "MLEADER", "MULTILEADER", "MLeader", "MultiLeader"),
    ("49", "TOLERANCE", "TOLERANCE", "Tolerance", "Tolerance"), ("50", "MLINE", "MLINE", "MLine", "MLine"),
    ("52", "BLOCK_HEADER", "BLOCK_RECORD", "BlockRecord|Block", "BlockRecord"),
    ("54", "LAYER", "LAYER", "Layer", "Layer"), ("56", "STYLE", "STYLE", "Textstyle", "Textstyle"),
    ("58", "LTYPE", "LTYPE", "LType", "LineType"), ("60", "VIEW", "VIEW", "View", "View"),
    ("62", "UCS", "UCS", "UCS", "UCS"), ("64", "VPORT", "VPORT", "Vport", "Vport"),
    ("66", "APPID", "APPID", "AppId", "AppId"), ("68", "DIMSTYLE", "DIMSTYLE", "Dimstyle", "Dimstyle"),
    ("70", "VIEWPORT_ENTITY_HEADER", "-", "ViewportEntityHeader", "-"),
    ("71", "AcDbAnnotScaleObjectContextData", "ACDB_ANNOTSCALEOBJECTCONTEXTDATA_CLASS", "-", "-"),
    ("72", "GROUP", "GROUP", "Group", "Group"), ("73", "MLINESTYLE", "MLINESTYLE", "MLineStyle", "MLineStyle"),
    ("74", "DICTIONARYVAR", "DICTIONARYVAR", "DictionaryVar", "DictionaryVar"),
    ("75", "HATCH", "HATCH", "Hatch", "Hatch"), ("76", "FIELD", "FIELD", "Field", "Field"),
    ("77", "FIELDLIST", "FIELDLIST", "FieldList", "FieldList"), ("78", "GEODATA", "GEODATA", "GeoData", "GeoData"),
    ("79", "IDBUFFER", "IDBUFFER", "IDBuffer", "IDBuffer"), ("80", "IMAGE", "IMAGE", "Image", "Image"),
    ("81", "IMAGEDEF", "IMAGEDEF", "ImageDef", "ImageDef"),
    ("82", "IMAGEDEF_REACTOR", "IMAGEDEF_REACTOR", "ImageDefinitionReactor", "ImageDefReactor"),
    ("83", "LAYER_INDEX", "LAYER_INDEX", "LayerIndex", "LayerIndex"), ("84", "LAYOUT", "LAYOUT", "Layout", "Layout"),
    ("85", "LWPOLYLINE", "LWPOLYLINE", "LWPolyline", "LWPolyline"),
    ("86", "MLeaderAnnotContext", "ACDB_MLEADEROBJECTCONTEXTDATA_CLASS", "-", "-"),
    ("87", "MLEADERSTYLE", "MLEADERSTYLE", "MLeaderStyle", "MLeaderStyle"),
    ("88", "OLE2FRAME", "OLE2FRAME", "Ole2Frame", "Ole2Frame"),
    ("89", "AcDbObjectContextData", "OBJECTCONTEXTDATA", "-", "-"),
    ("90", "PROXY", "ACAD_PROXY_ENTITY", "ProxyEntity", "ProxyEntity"),
    ("91", "RASTERVARIABLES", "RASTERVARIABLES", "RasterVariables", "RasterVariables"),
    ("92", "SCALE", "SCALE", "Scale", "Scale"), ("93", "SORTENTSTABLE", "SORTENTSTABLE", "SortEntsTable", "SortEntsTable"),
    ("94", "SPATIAL_FILTER", "SPATIAL_FILTER", "SpatialFilter", "SpatialFilter"),
    ("95", "SPATIAL_INDEX", "SPATIAL_INDEX", "SpatialIndex", "SpatialIndex"),
    ("96", "TABLE", "ACAD_TABLE", "Table", "Table"), ("97", "TABLECONTENT", "TABLECONTENT", "TableContentObject", "TableContent"),
    ("101", "TABLESTYLE", "TABLESTYLE", "TableStyle", "TableStyle"),
    ("102", "CELLSTYLEMAP", "CELLSTYLEMAP", "CellStyleMap", "CellStyleMap"),
    ("103", "TABLEGEOMETRY", "TABLEGEOMETRY", "TableGeometry", "TableGeometry"),
    ("104", "XRECORD", "XRECORD", "XRecord", "XRecord"),
]


def tracked_text(pattern: str) -> str:
    names = subprocess.run(["git", "ls-files", pattern], cwd=ROOT, check=True,
                           capture_output=True, text=True).stdout.split()
    return "\n".join((ROOT / n).read_text(errors="replace") for n in names)


def scan() -> dict:
    src = tracked_text("src/*.cpp") + "\n" + tracked_text("src/intern/*.cpp")
    return {
        "parse": set(re.findall(r"bool DRW_(\w+)::parseDwg\(", src)),
        "encode": set(re.findall(r"bool DRW_(\w+)::encodeDwg\(", src)),
        "write": set(re.findall(r"^\s*(?:bool|void) dxfRW::write(\w+)\(", src, re.M)),
        "quoted": set(re.findall(r'"([A-Z0-9_]+)"', src)),
    }


def has(options: str, present: set[str]) -> bool | None:
    if options == "-":
        return None
    return any(o in present for o in options.split("|"))


def matrix(found: dict) -> list[dict]:
    rows = []
    for ref, name, dxf, cls, wr in ROWS:
        rows.append({
            "ref": ref, "name": name,
            "dwg_decode": has(cls, found["parse"]), "dwg_encode": has(cls, found["encode"]),
            "dxf_read": has(dxf, found["quoted"]), "dxf_write": has(wr, found["write"]),
        })
    return rows


def summary(rows: list[dict]) -> dict:
    out = {"rows": len(rows)}
    for op in OPS:
        out[op] = sum(1 for r in rows if r[op] is True)
        out[op + "_missing"] = sum(1 for r in rows if r[op] is False)
    return out


def markdown(rows: list[dict], total: dict) -> str:
    mark = {True: "x", False: " ", None: "-"}
    lines = ["# Coverage matrix (heuristic, name-scan based)", "",
             "| ODA | type | " + " | ".join(OPS) + " |", "|---|---|" + "---|" * len(OPS)]
    lines += [f"| {r['ref']} | {r['name']} | " + " | ".join(mark[r[o]] for o in OPS) + " |" for r in rows]
    lines += ["", "Totals: " + ", ".join(f"{op} {total[op]}/{total['rows']}" for op in OPS)]
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--json")
    ap.add_argument("--markdown")
    ap.add_argument("--compare", help="baseline JSON; exit 1 if any covered cell regressed")
    a = ap.parse_args()
    rows = matrix(scan())
    total = summary(rows)
    if a.json:
        Path(a.json).write_text(json.dumps({"summary": total, "rows": rows}, indent=1) + "\n")
    if a.markdown:
        Path(a.markdown).write_text(markdown(rows, total))
    print(", ".join(f"{op} {total[op]}/{total['rows']}" for op in OPS))
    if a.compare:
        base = {r["name"]: r for r in json.loads(Path(a.compare).read_text())["rows"]}
        lost = [f"{r['name']}:{o}" for r in rows for o in OPS
                if base.get(r["name"], {}).get(o) is True and r[o] is not True]
        if lost:
            print("regressions:", ", ".join(lost))
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
