#!/usr/bin/env python3
"""Inventory associative-constraint parser, graph, and output owners without claiming evaluation."""

import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path


SOURCE_FILES = (
    "src/drw_objects.h",
    "src/drw_objects.cpp",
    "src/drw_interface.h",
    "src/intern/dwgreader.cpp",
    "src/intern/dxf_staged_output.h",
    "src/libdxfrw.h",
    "src/libdxfrw.cpp",
    "src/libdwgr.cpp",
    "src/intern/dwgwriter15.cpp",
    "dwg2dxf/dx_iface.cpp",
)

LOCATORS = {
    "typed_inline_constraint_node_model": (
        "src/drw_objects.h", "struct DRW_AssociativeConstraintNode {"),
    "separate_registered_candidate_model": (
        "src/drw_objects.h", "struct DRW_ConstraintGroupCandidate {"),
    "associative_object_shell": (
        "src/drw_objects.h", "class DRW_AssociativeObject : public DRW_TableEntry"),
    "inline_node_dependency_roles": (
        "src/drw_objects.h", "m_geometryDependencyHandle"),
    "dxf_constraint_group_parser": (
        "src/drw_objects.cpp", "bool DRW_AssociativeObject::parseCode("),
    "dwg_constraint_group_parser": (
        "src/drw_objects.cpp", "bool DRW_AssociativeObject::parseDwgConstraintCandidate("),
    "ac1024_typed_profile_boundary": (
        "src/drw_objects.cpp", "AC1024 ACDBASSOC2DCONSTRAINTGROUP fixed header and bounded action handles"),
    "ac1032_registered_candidate_decoder": (
        "src/drw_objects.cpp", "bool drwDecodeConstraintGroupCandidate("),
    "dynamic_custom_class_dispatch": (
        "src/intern/dwgreader.cpp", 'rn.rfind("ACDBASSOC", 0) == 0'),
    "partial_constraint_group_raw_preservation": (
        "src/intern/dwgreader.cpp", "const bool partialConstraintGroupBody ="),
    "staged_raw_replay_constraint_gate": (
        "src/intern/dxf_staged_output.h", 'if (m_recordName == "ACDBASSOC2DCONSTRAINTGROUP")'),
    "public_associative_callback": (
        "src/drw_interface.h", "virtual void addAssociativeObject("),
    "public_constraint_writer_entry": (
        "src/libdxfrw.h", "bool writeAssociativeConstraintGroup(DRW_AssociativeObject *ent);"),
    "dxf_constraint_group_writer": (
        "src/libdxfrw.cpp", "bool dxfRW::writeAssociativeConstraintGroup("),
    "dxf_writer_version_gate": (
        "src/libdxfrw.cpp", "|| version != DRW::AC1024"),
    "custom_class_metadata": (
        "src/libdxfrw.cpp", '{"ACDBASSOC2DCONSTRAINTGROUP", "AcDbAssoc2dConstraintGroup"'),
    "adapter_callback_owner": (
        "dwg2dxf/dx_iface.cpp", "void dx_iface::addAssociativeObject("),
    "adapter_graph_role_gate": (
        "dwg2dxf/dx_iface.cpp", "ACDBASSOC2DCONSTRAINTGROUP action is not an owned AC1024 dependency"),
    "adapter_constraint_node_gate": (
        "dwg2dxf/dx_iface.cpp", "ACDBASSOC2DCONSTRAINTGROUP node is outside the witnessed AC1024 class/DataKind profile"),
}

DWG_OUTPUT_SEARCH = (
    "src/libdwgr.cpp",
    "src/intern/dwgwriter15.cpp",
)
DWG_OUTPUT_NEEDLES = (
    "writeAssociativeConstraintGroup",
    "ACDBASSOC2DCONSTRAINTGROUP",
)

EVIDENCE_FILES = (
    "docs/research/p4-ac1024-associative-constraint-group-dxf-writer-2026-10-30.json",
    "docs/research/p4-ac1024-constraint-group-physical-output-readback-2026-10-31.json",
    "docs/research/p4-ac1027-libredwg-constraints-source-callback-profile-2026-11-14.json",
    "docs/research/p4-ac1032-forum-constraint-registry-candidate-2026-11-10.json",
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
        default=Path("docs/research/p5g-constraint-evaluator-owner-inventory-2026-12-02.json"))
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

    dwg_output_matches = {}
    for relative in DWG_OUTPUT_SEARCH:
        dwg_output_matches[relative] = {}
        for needle in DWG_OUTPUT_NEEDLES:
            hits = [number for number, line in enumerate(texts[relative].splitlines(), 1)
                    if needle in line]
            if hits:
                raise ValueError("unexpected typed DWG constraint-writer owner: "
                                 + relative + " " + needle)
            dwg_output_matches[relative][needle] = []

    evidence = {}
    parsed = {}
    for relative in EVIDENCE_FILES:
        data = committed_bytes(revision, relative)
        evidence[relative] = {"sha256": sha256(data)}
        parsed[relative] = json.loads(data)

    ac1024 = parsed[EVIDENCE_FILES[1]]
    ac1027 = parsed[EVIDENCE_FILES[2]]
    ac1032 = parsed[EVIDENCE_FILES[3]]
    if ac1024.get("status") != "PHYSICAL_GROUP_AND_399_INLINE_NODES_OUTPUT_READBACK_CLOSED":
        raise ValueError("AC1024 selected output receipt disposition changed")
    if ac1027.get("status") != "P4_A_AC1027_SOURCE_AND_CALLBACK_IDENTITY_CAPTURED":
        raise ValueError("AC1027 source/callback receipt disposition changed")
    if ac1032.get("status") != "PARTIAL_BOUNDED_REGISTRY_CANDIDATE_NO_OUTPUT_ADMISSION":
        raise ValueError("AC1032 registered-candidate disposition changed")

    ac1024_source = ac1024["source"]
    ac1027_source = ac1027["source"]
    ac1032_source = ac1032["source"]
    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "id": "p5g-constraint-evaluator-owner-inventory-2026-12-02",
        "date": "2026-12-02",
        "slice": "P5-G.1.s01",
        "status": "CURRENT_SOURCE_OWNER_INVENTORY_COMPLETE_SOLVER_AND_NATIVE_GATES_OPEN",
        "supportClaimEffect": "none",
        "scope": "Current source-owner inventory for the ACDBASSOC2DCONSTRAINTGROUP shell, inline and registered constraint-node models, reader dispatch, graph validation, typed DXF output, and preserved raw candidates. It identifies serialization/graph owners but no constraint solver or evaluated before/after behavior.",
        "source": {
            "revision": revision,
            "trackedSourceFiles": sources,
            "anchors": anchors,
            "dwgWriterSearch": {
                "files": list(DWG_OUTPUT_SEARCH),
                "terms": list(DWG_OUTPUT_NEEDLES),
                "matches": dwg_output_matches,
            },
        },
        "owners": {
            "objectModel": "DRW_AssociativeObject and DRW_AssociativeConstraintNode store a bounded AC1024 inline constraint profile and dependency references. DRW_ConstraintGroupCandidate is a separate partial registered-node candidate; its classDataParsed field remains false for peer-derived AC1032 bodies.",
            "reader": "src/intern/dwgreader.cpp resolves associative custom-class identity and delivers typed prefixes with a raw unsupported-object carrier. A partial constraint-group prefix is explicitly marked unvalidated for raw replay.",
            "parser": "src/drw_objects.cpp owns DXF subclass parsing, AC1024 inline DWG constraint-group parsing, and a separate opt-in AC1032 candidate decoder. These decoders expose source fields and node geometry; they do not evaluate constraint equations or mutate constrained geometry.",
            "graphAndOutput": "dwg2dxf/dx_iface.cpp checks the selected AC1024 group's action ownership, node class/data kind, dependency roles, and staged graph before whole-document output.",
            "dxfWriter": "src/libdxfrw.cpp dxfRW::writeAssociativeConstraintGroup admits one complete AC1024 class-version-1 inline-node profile. It serializes the group record and is not a DWG writer or solver.",
            "dwgOutput": "The inspected src/libdwgr.cpp and src/intern/dwgwriter15.cpp writer files contain neither an ACDBASSOC2DCONSTRAINTGROUP route nor a writeAssociativeConstraintGroup implementation. The class metadata anchor is in src/libdxfrw.cpp and belongs to the DXF reader/writer registry. This inventory does not identify a typed associative constraint-group DWG output route.",
            "consumerCallback": "DRW_Interface::addAssociativeObject forwards decoded object data to adapters; it does not provide an evaluation callback or define an independent constraint engine.",
            "evaluation": "No solver/evaluator owner or verified constraint mutation operation is identified in the mapped libdxfrw parser, callback, graph, and writer paths. Native or independent evaluation remains unobserved.",
        },
        "existingProfiles": {
            "AC1024": {
                "sourcePath": ac1024_source["path"],
                "sha256": ac1024_source["sha256"],
                "version": ac1024_source["version"],
                "groupHandle": ac1024_source["groupHandle"],
                "sourceGroupVersion": ac1024_source["sourceGroupVersion"],
                "actionCount": ac1024_source["actionCount"],
                "nodeCount": ac1024_source["nodeCount"],
                "outputGroupBodyVersion": ac1024_source["outputGroupBodyVersion"],
                "limit": "The receipt closes physical output/readback for its admitted graph profile, but explicitly lacks independent CAD semantics, native-platform and 3D-kernel qualification; unsupported nodes remain refused.",
            },
            "AC1027": {
                "producer": ac1027_source.get("producer"),
                "repository": ac1027_source.get("repository"),
                "sha256": ac1027_source.get("sha256"),
                "provenanceLimit": ac1027_source.get("provenanceLimit"),
                "limit": "LibreDWG-authored source/callback identity is not an AutoCAD or native before/after solver witness.",
            },
            "AC1032": {
                "path": ac1032_source.get("path"),
                "sha256": ac1032_source.get("sha256"),
                "object": ac1032_source.get("object"),
                "integrity": ac1032_source.get("integrity"),
                "limit": "The bounded registry candidate has no output admission and unresolved source integrity; it cannot establish an AC1032 evaluator model.",
            },
        },
        "priorEvidence": evidence,
        "evaluationDisposition": "No verified constraint parameters with native before/after values, independent evaluator comparison, or geometry mutation result is represented by these receipts. Existing typed source fields and output round-trip remain separate from solving semantics.",
        "remainingGates": [
            "Obtain a populated native constraint model with known constraint types, parameter values, dependency identities, and a recorded before/after edit or solve operation.",
            "Bind all nodes, action/dependency owners, geometry targets, parameter values, body spans, graph directions, and version/maintenance profile to that same source.",
            "Determine whether an independent evaluator can reproduce the native values; otherwise keep the selected profile opaque or explicitly refused for editing.",
            "Implement only the witnessed model and requested evaluation/output route, retaining full graph checks and raw fallback for unsupported records.",
            "Verify invalid/missing/wrong-kind dependencies, cycles, truncation, atomic destination preservation, corrected retry, independent readback, and native reopen before closing P5-G.",
        ],
        "commands": {
            "reproduce": "python3 -B tools/research/p5g_constraint_evaluator_owner_inventory.py --revision " + revision,
            "scope": "Read-only committed-source and prior-receipt inventory. It does not parse a drawing, solve a constraint system, change codec behavior, or qualify dynamic editing.",
        },
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "receipt": str(args.output),
        "revision": revision,
        "sourceFiles": len(sources),
        "ownerAnchors": len(anchors),
        "priorReceipts": len(evidence),
        "AC1024Nodes": ac1024_source["nodeCount"],
        "AC1027Producer": ac1027_source.get("producer"),
        "AC1032OutputAdmission": ac1032["status"],
        "evaluationDisposition": "not established",
        "supportClaimEffect": "none",
    }, indent=2))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError,
            RuntimeError) as error:
        print("P5-G constraint evaluator owner inventory: " + str(error), file=sys.stderr)
        sys.exit(2)
