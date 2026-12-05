#!/usr/bin/env python3
"""Pin TABLE, TABLESTYLE, and CELLSTYLEMAP precedence owners without inferring precedence."""

import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path


SOURCE_FILES = (
    "src/drw_entities.h",
    "src/drw_entities.cpp",
    "src/drw_objects.h",
    "src/drw_objects.cpp",
    "src/drw_interface.h",
    "src/intern/dwgreader.cpp",
    "src/intern/dwgwriter15.cpp",
    "src/libdxfrw.cpp",
    "src/libdwgr.cpp",
    "dwg2dxf/dx_iface.cpp",
)

LOCATORS = {
    "table_cell_override_model": (
        "src/drw_entities.h", "struct DRW_TableCell {"),
    "table_row_and_column_style_ids": (
        "src/drw_entities.h", "struct DRW_TableColumn {"),
    "table_content_style_reference": (
        "src/drw_entities.h", "struct DRW_TableContent {"),
    "table_level_override_fields": (
        "src/drw_entities.h", "std::array<DRW_DwgCmColor, 3> m_tableRowTextColors;"),
    "table_dxf_scoped_style_metadata": (
        "src/drw_entities.h", "struct DRW_TableContentDxfMetadata {"),
    "layer_model_and_defaults": (
        "src/drw_objects.h", "class DRW_Layer : public DRW_TableEntry"),
    "layer_default_color_and_lineweight": (
        "src/drw_objects.h", "color = 7;                           // default BYLAYER (256)"),
    "layer_dxf_parser": (
        "src/drw_objects.cpp", "bool DRW_Layer::parseCode("),
    "layer_dwg_parser": (
        "src/drw_objects.cpp", "bool DRW_Layer::parseDwg("),
    "layer_dxf_writer": (
        "src/libdxfrw.cpp", "bool dxfRW::writeLayer(DRW_Layer *ent)"),
    "table_dxf_parser": (
        "src/drw_entities.cpp", "bool DRW_Table::parseCode("),
    "table_dwg_parser": (
        "src/drw_entities.cpp", "bool DRW_Table::parseDwg("),
    "standalone_table_content_parser": (
        "src/drw_entities.cpp", "bool DRW_TableContentObject::parseDwg("),
    "table_style_default_and_row_models": (
        "src/drw_objects.h", "class DRW_TableStyle : public DRW_TableEntry"),
    "cell_style_map_model": (
        "src/drw_objects.h", "class DRW_CellStyleMap : public DRW_TableEntry"),
    "table_style_dxf_parser": (
        "src/drw_objects.cpp", "bool DRW_TableStyle::parseCode("),
    "table_style_dwg_parser": (
        "src/drw_objects.cpp", "bool DRW_TableStyle::parseDwg("),
    "cell_style_map_dxf_parser": (
        "src/drw_objects.cpp", "bool DRW_CellStyleMap::parseCode("),
    "cell_style_map_dwg_parser": (
        "src/drw_objects.cpp", "bool DRW_CellStyleMap::parseDwg("),
    "table_style_dispatch_callback": (
        "src/intern/dwgreader.cpp", "intfa.addTableStyle(e);"),
    "table_content_dispatch_callback": (
        "src/intern/dwgreader.cpp", "intfa.addTableContent(e);"),
    "cell_style_map_dispatch_callback": (
        "src/intern/dwgreader.cpp", "intfa.addCellStyleMap(e);"),
    "table_callback_contract": (
        "src/drw_interface.h", "virtual void addTable(const DRW_Table &data)"),
    "table_style_callback_contract": (
        "src/drw_interface.h", "virtual void addTableStyle(const DRW_TableStyle &data)"),
    "table_dxf_writer": (
        "src/libdxfrw.cpp", "bool dxfRW::writeTable(DRW_Table *ent)"),
    "table_style_dxf_writer": (
        "src/libdxfrw.cpp", "bool dxfRW::writeTableStyle("),
    "cell_style_map_dxf_writer": (
        "src/libdxfrw.cpp", "bool dxfRW::writeCellStyleMap("),
    "table_style_dwg_writer": (
        "src/intern/dwgwriter15.cpp", "bool dwgWriter15::writeTableStyle("),
    "adapter_table_style_staged_body_check": (
        "dwg2dxf/dx_iface.cpp", "TABLESTYLE staged TABLESTYLE field/body decode mismatch"),
    "adapter_cell_style_map_staged_body_check": (
        "dwg2dxf/dx_iface.cpp", "TABLESTYLE staged CELLSTYLEMAP body mismatch"),
    "adapter_table_content_refusal": (
        "dwg2dxf/dx_iface.cpp", "TABLECONTENT linked cell lacks one emitted DATALINK target"),
}

EVIDENCE_FILES = (
    "docs/research/p5e-selected-owner-inventory-2026-12-02.json",
    "docs/research/p5-ac1018-table-cell-appearance-overrides-dwg-writer-2026-11-08.json",
)


def git(*args):
    result = subprocess.run(["git", *args], stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, check=False)
    if result.returncode:
        raise RuntimeError(result.stderr.decode(errors="replace").strip())
    return result.stdout


def committed_bytes(revision, relative):
    return git("show", revision + ":" + relative)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--revision", default="HEAD",
                        help="commit whose tracked source and evidence are inspected")
    parser.add_argument(
        "--output", type=Path,
        default=Path("docs/research/p5f-table-layer-cell-precedence-owner-inventory-2026-12-02.json"))
    args = parser.parse_args()

    revision = git("rev-parse", "--verify", args.revision + "^{commit}").decode().strip()
    sources = {}
    texts = {}
    for relative in SOURCE_FILES:
        data = committed_bytes(revision, relative)
        texts[relative] = data.decode("utf-8", errors="replace")
        blob = git("rev-parse", revision + ":" + relative).decode().strip()
        sources[relative] = {"gitBlob": blob, "sha256": sha256(data)}

    anchors = {}
    for name, (relative, needle) in LOCATORS.items():
        matches = [number for number, line in enumerate(texts[relative].splitlines(), 1)
                   if needle in line]
        if not matches:
            raise ValueError("source owner anchor missing: " + name)
        anchors[name] = {"path": relative, "needle": needle,
                         "lineNumbers": matches}

    evidence = {}
    parsed = {}
    for relative in EVIDENCE_FILES:
        data = committed_bytes(revision, relative)
        evidence[relative] = {"sha256": sha256(data)}
        parsed[relative] = json.loads(data)

    pool = parsed[EVIDENCE_FILES[0]]
    generated_cell = parsed[EVIDENCE_FILES[1]]
    if pool.get("schema") != "p5-e-selected-owner-inventory-v1":
        raise ValueError("selected P5-E owner inventory schema changed")
    if generated_cell.get("status") != "implemented_generated_codec_self_consistency_only":
        raise ValueError("generated cell-control disposition changed")

    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "id": "p5f-table-layer-cell-precedence-owner-inventory-2026-12-02",
        "date": "2026-12-02",
        "slice": "P5-F.1.s01",
        "status": "CURRENT_SOURCE_OWNER_INVENTORY_COMPLETE_PRECEDENCE_AND_NATIVE_GATES_OPEN",
        "supportClaimEffect": "none",
        "scope": "Current source-owner inventory for table-level, row/column/cell override storage, TABLESTYLE defaults, CELLSTYLEMAP records, parser/callback/writer routes, and staged output checks. It does not select a winning value or claim CAD rendering behavior.",
        "source": {
            "revision": revision,
            "trackedSourceFiles": sources,
            "anchors": anchors,
        },
        "owners": {
            "tableValues": "DRW_Table and DRW_TableContent model table-level flags and colors, per-row and per-column style IDs, per-cell style IDs and override flags, and scoped DXF metadata. DRW_Table::parseCode and parseDwg own the corresponding input paths.",
            "layerValues": "DRW_Layer owns layer color, truecolor/name, linetype, lineweight, plot state, and material/plot-style references with its own defaults and DXF/DWG parsers. dxfRW::writeLayer validates and serializes that resource; this does not define how a table consumer resolves BYLAYER against table or cell overrides.",
            "styleDefaults": "DRW_TableStyle models table defaults, title/header/data row styles, the legacy table-cell style, and the bounded R2010+ cell-style records. Its DXF and DWG parsers are in src/drw_objects.cpp.",
            "customCellStyles": "DRW_CellStyleMap owns the separate custom cell-style map; it has its own DXF/DWG parser and writer path. The source inventory does not infer the relationship between a map entry and a TABLE cell absent a producer witness.",
            "dispatchAndCallbacks": "src/intern/dwgreader.cpp dispatches TABLESTYLE, standalone TABLECONTENT, and CELLSTYLEMAP callbacks; DRW_Interface exposes callbacks, with default no-op behavior for the newer object callbacks.",
            "serialization": "src/libdxfrw.cpp owns DXF TABLE/TABLESTYLE/CELLSTYLEMAP output. src/intern/dwgwriter15.cpp owns the typed DWG TABLESTYLE path. The observed writer gates are profile-specific and do not establish native precedence.",
            "adapterAndStagedInspection": "dwg2dxf/dx_iface.cpp retains typed resources, checks rooted style dependencies, and compares staged TABLESTYLE/CELLSTYLEMAP bodies with typed source models before publication.",
            "nativeRendering": "No TABLE renderer is represented by these libdxfrw callback and serialization owners. Native resolution of competing table, layer, row, column, cell, and content values belongs to a CAD consumer and remains unobserved in this slice.",
        },
        "observations": {
            "representations": [
                "TABLE-level row text/fill and border overrides are separate from per-cell appearance fields.",
                "Rows, columns, cells, and formatted table content retain distinct style IDs or override-style kinds.",
                "LAYER retains independent BYLAYER defaults and appearance/resource fields.",
                "TABLESTYLE supplies defaults/row styles and CELLSTYLEMAP is a distinct custom-style record.",
                "DXF-only table metadata retains nested table/column/row/cell scopes and cell-content formats.",
            ],
            "precedenceDisposition": "Not established. Distinct storage and writer validation do not tell whether absent, explicit-default, and nondefault values resolve from TABLESTYLE, layer, row, column, cell, or content in a native CAD renderer.",
            "producerWitness": "The selected Pool_Detail AC1021 receipt is a local source and callback owner inventory with unauthenticated original producer operation; it does not establish the P5-F competing-value matrix. The selected AC1018 appearance receipt uses generated codec controls and explicitly lacks native rendering evidence.",
        },
        "priorEvidence": {
            EVIDENCE_FILES[0]: {
                "sha256": evidence[EVIDENCE_FILES[0]]["sha256"],
                "sourceRevision": pool.get("head"),
                "limits": "Selected AC1021 TABLESTYLE/CELLSTYLEMAP owner inventory; no authenticated creation operation, full physical wire graph, emitted style values, or native reopen.",
            },
            EVIDENCE_FILES[1]: {
                "sha256": evidence[EVIDENCE_FILES[1]]["sha256"],
                "scope": generated_cell["scope"],
                "limits": generated_cell["limitations"],
            },
        },
        "remainingGates": [
            "Obtain a producer-backed TABLE with competing table, layer, row/column, and cell values and a documented absent/default/nondefault matrix.",
            "Bind exact source fields, style/resource identities, version, entity and style graph, and source-to-model value origins for that matrix.",
            "Implement explicit precedence only after the source and consumer semantics are established; preserve distinctions through output and remapping.",
            "Check wrong/missing layer and style targets, destination preservation and corrected retry, independent output readback, and native render after reopen.",
            "Keep the original P5-F parent exit open until the witnessed precedence matrix and matching native output pass.",
        ],
        "commands": {
            "reproduce": "python3 -B tools/research/p5f_table_layer_cell_precedence_owner_inventory.py --revision " + revision,
            "scope": "Read-only inventory of committed source blobs and existing receipts. It does not parse a drawing, run a producer or consumer, change codec behavior, or qualify precedence/output.",
        },
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "receipt": str(args.output),
        "revision": revision,
        "sourceFiles": len(sources),
        "ownerAnchors": len(anchors),
        "priorEvidence": len(evidence),
        "precedenceDisposition": "not established",
        "supportClaimEffect": "none",
    }, indent=2))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError,
            RuntimeError) as error:
        print("P5-F TABLE precedence owner inventory: " + str(error), file=sys.stderr)
        sys.exit(2)
