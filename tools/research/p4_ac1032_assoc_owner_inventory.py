#!/usr/bin/env python3
"""Inventory current AC1032 associative class, parser, and output owners."""

import argparse
import hashlib
import json
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path


SOURCE_FILES = (
    "src/intern/dwgreader.cpp",
    "src/intern/dwgreader.h",
    "src/drw_objects.cpp",
    "src/drw_objects.h",
    "src/drw_interface.h",
    "src/libdxfrw.cpp",
    "src/libdxfrw.h",
    "src/intern/dxf_staged_output.h",
)
LOCATORS = {
    "class_registry_network": (
        "src/libdxfrw.cpp", '{"ACDBASSOCNETWORK", "AcDbAssocNetwork"'),
    "dynamic_custom_class_associative_route": (
        "src/intern/dwgreader.cpp", 'rn.rfind("ACDBASSOC", 0) == 0'),
    "typed_callback_delivery": (
        "src/intern/dwgreader.cpp", "intfa.addAssociativeObject(e);"),
    "parallel_raw_object_delivery": (
        "src/intern/dwgreader.cpp", "makeRawObject(oType, cit->second"),
    "shell_class": (
        "src/drw_objects.h", "class DRW_AssociativeObject : public DRW_TableEntry"),
    "network_dwgbuffer_parser": (
        "src/drw_objects.cpp", 'if (rn == "ACDBASSOCNETWORK") {'),
    "ac1032_class_version2_handle_role_gate": (
        "src/drw_objects.cpp", "m_classVersion == 2u"),
    "ac1032_candidate_not_semantically_admitted": (
        "src/drw_objects.cpp", "m_networkFieldsParsed stays"),
    "callback_contract": (
        "src/drw_interface.h", "virtual void addAssociativeObject("),
    "raw_replay_network_gate": (
        "src/intern/dxf_staged_output.h", 'if (m_recordName == "ACDBASSOCNETWORK")'),
    "dxf_network_writer_owner": (
        "src/libdxfrw.cpp", "bool dxfRW::writeAssociativeNetwork("),
    "dxf_network_writer_ac1024_gate": (
        "src/libdxfrw.cpp", "if (version != DRW::AC1024)"),
    "dxf_network_writer_requires_qualified_class1": (
        "src/libdxfrw.cpp", "if (!ent->m_networkFieldsParsed || ent->m_classVersion != 1u"),
}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def git(*args):
    result = subprocess.run(["git", *args], stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, check=False)
    if result.returncode:
        raise RuntimeError(result.stderr.decode(errors="replace").strip())
    return result.stdout.decode().strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--sample", type=Path,
        default=Path("/Users/dli/dev/libredwg/test/test-data/example_2018.dwg"))
    parser.add_argument(
        "--revision", default="HEAD",
        help="committed source revision to inventory (working-tree edits are excluded)")
    parser.add_argument(
        "--output", type=Path,
        default=Path("docs/research/p4-ac1032-assoc-owner-inventory-2026-12-02.json"))
    args = parser.parse_args()

    revision = git("rev-parse", args.revision)

    source_files = {}
    texts = {}
    for relative in SOURCE_FILES:
        data = subprocess.check_output(["git", "show", revision + ":" + relative])
        texts[relative] = data.decode("utf-8", errors="replace")
        source_files[relative] = {
            "sha256": sha256(data),
            "gitBlob": git("rev-parse", revision + ":" + relative),
        }

    anchors = {}
    for name, (relative, needle) in LOCATORS.items():
        lines = texts[relative].splitlines()
        matches = [index for index, line in enumerate(lines, 1)
                   if needle in line]
        if not matches:
            raise ValueError("source owner anchor missing: " + name)
        anchors[name] = {"path": relative, "needle": needle,
                         "lineNumbers": matches}

    sample_hash = sha256(args.sample.read_bytes())
    expected_sample_hash = (
        "7bc7721224003062b237845842b7a976e46771c37eba6833b9ed3712e7a5a65a"
    )
    if sample_hash != expected_sample_hash:
        raise ValueError("AC1032 candidate sample differs from the existing source receipt")

    evidence_paths = [
        "docs/research/p4-ac1032-assocnetwork-candidate-fields-2026-11-09.json",
        "docs/research/p4-ac1032-forum-assocnetwork-source-spans-2026-11-10.json",
    ]
    evidence = {path: {"sha256": sha256(Path(path).read_bytes())}
                for path in evidence_paths}
    candidate = json.loads(Path(evidence_paths[0]).read_text())
    forum = json.loads(Path(evidence_paths[1]).read_text())

    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "id": "p4-ac1032-assoc-owner-inventory-2026-12-02",
        "date": datetime.now(timezone.utc).date().isoformat(),
        "slice": "P4-B.1.s01",
        "status": "CURRENT_SOURCE_OWNER_INVENTORY_COMPLETE_WIRE_AND_OUTPUT_GATES_OPEN",
        "supportClaimEffect": "none",
        "scope": "Current source-owner inventory for associative custom-object class resolution, ACDBASSOC* DWG dispatch, DRW_AssociativeObject prefix parsing, callback/raw carrier delivery, and the AC1024-only network writer profile. No AC1032 wire, graph, writer, or native support claim.",
        "source": {
            "revision": revision,
            "selection": "Owner source bytes and Git blobs are read from this pinned commit. Uncommitted worktree edits are excluded.",
            "trackedSourceFiles": source_files,
            "anchors": anchors,
            "dynamicTypeDisposition": "ACDBASSOC* objects enter the custom-class route through a class record resolved by classesmap and are dispatched by the resolved record name. This source path does not hardcode an AC1032 associative numeric oType. A real AC1032 trace remains required before claiming any numeric type code.",
        },
        "owners": {
            "classMetadata": "src/libdxfrw.cpp registry declares ACDBASSOCNETWORK/AcDbAssocNetwork and sibling class names for DXF class metadata.",
            "dwgDispatch": "src/intern/dwgreader.cpp resolves the custom class record, routes ACDBASSOC* to DRW_AssociativeObject, publishes addAssociativeObject and retains the corresponding raw unsupported carrier.",
            "commonDwgHeader": "DRW_AssociativeObject::parseDwg delegates the common object/table header to DRW_TableEntry::parseDwg before class-specific bodies.",
            "networkBody": "src/drw_objects.cpp owns the AcDbAssocAction and AcDbAssocNetwork body prefixes, transactional handle-stream decoding, class-version checks, action role retention, bounded body checks, and parse-status publication.",
            "consumerCallback": "DRW_Interface::addAssociativeObject is non-pure with an empty default, preserving existing subclass source compatibility; it does not itself admit serialization.",
            "rawReplayGate": "src/intern/dxf_staged_output.h requires m_networkFieldsParsed for ACDBASSOCNETWORK raw replay eligibility.",
            "dxfOutput": "dxfRW::writeAssociativeNetwork in src/libdxfrw.cpp admits target AC1024, m_networkFieldsParsed, class version 1 and a bounded closed record profile. AC1032 class-version-2 candidates fail this writer gate.",
        },
        "ac1032Candidate": {
            "sourcePath": str(args.sample),
            "sha256": sample_hash,
            "version": candidate["source"]["headerVersion"],
            "producerProvenance": candidate["source"]["producerProvenance"],
            "records": candidate["observedProfile"]["records"],
            "parserStatus": candidate["observedProfile"]["parserStatus"],
            "peer": candidate["independentPeer"],
            "peerLimit": "The peer executable is from the same LibreDWG source revision as the sample; field agreement is not independent producer provenance, normative class schema, native semantic validation, or output qualification.",
        },
        "secondSourceObservation": {
            "source": forum["source"],
            "nativeOwnerObservation": forum["nativeOwnerObservation"],
            "networkPrefixes": forum["productionRead"]["prefixes"],
            "peer": forum["peer"],
            "limit": "The forum owner chain is reported by a contributor and does not attest wire fields or a complete graph. The missing-handle warning has no attributed originating reference and is not evidence of a proven dangling edge.",
        },
        "normativeFinding": {
            "odaSpecSha256": candidate["normativeSource"]["sha256"],
            "classSchema": "No class-specific ACDBASSOCNETWORK schema was found in the supplied ODA v5.4.1 extraction. Primitive bit definitions do not qualify the inferred class-specific AC1032 schema.",
        },
        "evidence": evidence,
        "remainingGates": [
            "Bind AC1032 class-version-2 network fields and action roles to versioned authority or an independently produced, fully attributed native source.",
            "Resolve the ACDBASSOC2DCONSTRAINTGROUP body and full network/action/dependency owner graph; do not infer missing references from unattributed peer warnings.",
            "Keep m_networkFieldsParsed false for AC1032; strict writer and raw staged output remain closed to the unqualified profile.",
            "Require graph closure, staged ASCII/Binary identity checks, refusal with destination preservation, corrected retry, independent readback and native consumer evidence before output or support claims.",
        ],
        "commands": {
            "reproduce": f"python3 -B tools/research/p4_ac1032_assoc_owner_inventory.py --revision {revision} --sample {args.sample}",
            "scope": "Read-only inventory of the pinned committed source blobs and selected input hashes. Working-tree edits are excluded. It does not parse a DWG, run a native producer, change source, or qualify any output profile.",
        },
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "receipt": str(args.output),
        "revision": revision,
        "sourceFiles": len(source_files),
        "ownerAnchors": len(anchors),
        "AC1032Sample": sample_hash,
        "supportClaimEffect": "none",
    }, indent=2))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError,
            RuntimeError) as error:
        print("AC1032 associative owner inventory: " + str(error), file=sys.stderr)
        sys.exit(2)
