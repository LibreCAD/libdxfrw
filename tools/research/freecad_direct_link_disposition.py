#!/usr/bin/env python3
"""Verify the pinned FreeCAD Import module's direct libdxfrw boundary."""

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path


INVENTORY = Path(
    "docs/research/p8d5-freecad-importer-input-inventory-2026-12-01.json"
)
SOURCE_PATHS = (
    "src/Mod/Import/App/dxf/ImpExpDxf.cpp",
    "src/Mod/Import/App/dxf/ImpExpDxf.h",
    "src/Mod/Import/App/dxf/dxf.cpp",
    "src/Mod/Import/App/dxf/dxf.h",
)
DIRECT_LINK_PATTERN = re.compile(r"(?i)(libdxfrw|DRW_[A-Za-z0-9_]*|dxfRW|dwgR)")


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run(command):
    result = subprocess.run(command, stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, check=False)
    if result.returncode:
        raise RuntimeError(
            f"command failed ({result.returncode}): {' '.join(command)}: "
            + result.stderr.decode(errors="replace").strip()
        )
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inventory", type=Path, default=INVENTORY)
    parser.add_argument("--import-module", type=Path, required=True)
    parser.add_argument("--converter", type=Path, required=True)
    parser.add_argument("--source-root", type=Path, required=True,
                        help="replayed FreeCAD tree with the pinned Import sources")
    parser.add_argument("--output", type=Path,
                        default=Path("docs/research/p0-cxx14-freecad-direct-link-disposition-2026-12-02.json"))
    args = parser.parse_args()

    inventory_bytes = args.inventory.read_bytes()
    inventory = json.loads(inventory_bytes)
    freecad = inventory["freecad"]
    codec = inventory["codec"]
    expected_module = freecad["actualImportModuleSha256"]
    expected_converter = codec["installedConverterSha256"]
    module_hash = sha256_file(args.import_module)
    converter_hash = sha256_file(args.converter)
    if module_hash != expected_module:
        raise ValueError("Import module does not match the pinned loaded runtime")
    if converter_hash != expected_converter:
        raise ValueError("converter does not match the pinned installed artifact")

    dependencies_output = run(["otool", "-L", str(args.import_module)]).decode()
    dependencies = [line.strip() for line in dependencies_output.splitlines()[1:]
                    if line.strip()]
    direct_libdxfrw_dependencies = [line for line in dependencies
                                    if DIRECT_LINK_PATTERN.search(line)]

    undefined = run(["nm", "-u", str(args.import_module)])
    all_symbols = run(["nm", "-a", str(args.import_module)])
    def demangle(symbol_bytes):
        result = subprocess.run(["c++filt"], input=symbol_bytes,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                check=False)
        if result.returncode:
            raise RuntimeError("c++filt failed: " + result.stderr.decode(errors="replace"))
        return result.stdout.decode(errors="replace")

    symbol_text = demangle(all_symbols)
    symbol_matches = [line for line in symbol_text.splitlines()
                      if DIRECT_LINK_PATTERN.search(line)]
    undefined_matches = [line for line in demangle(undefined).splitlines()
                         if DIRECT_LINK_PATTERN.search(line)]

    source_evidence = []
    for relative in SOURCE_PATHS:
        path = args.source_root / relative
        actual_hash = sha256_file(path)
        expected_hash = freecad["replayedFileSha256"][relative]
        if actual_hash != expected_hash:
            raise ValueError("FreeCAD source differs from replay pin: " + relative)
        source_text = path.read_text(encoding="utf-8-sig", errors="replace")
        source_matches = [line.strip() for line in source_text.splitlines()
                          if DIRECT_LINK_PATTERN.search(line)]
        source_evidence.append({
            "path": relative,
            "sha256": actual_hash,
            "directLibdxfrwTokens": source_matches,
        })

    run_result = inventory["run"]["freecadResult"]
    converter_run = run_result["converter"]
    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "date": "2026-12-02",
        "slice": "C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary",
        "status": "complete",
        "conclusion": "The selected FreeCAD workflow is an indirect CLI consumer. Its pinned Draft importer invokes a separate dwg2dxf executable, then FreeCAD's Import.so reads the produced DXF. The exact Import.so has no libdxfrw dynamic dependency, no matching DRW/libdxfrw symbols, and the pinned FreeCAD DXF implementation sources contain no direct libdxfrw tokens. This is not C++ API or ABI compatibility evidence.",
        "sourcePins": {
            "freecadCommit": freecad["sourceCommit"],
            "sourceArchiveSha256": freecad["sourceArchiveSha256"],
            "patchCount": freecad["patchCount"],
            "patchManifestSha256CanonicalJson": sha256_bytes(json.dumps(
                freecad["patchSha256"], sort_keys=True, separators=(",", ":")
            ).encode()),
            "replayReceiptSha256": freecad["replayJsonSha256"],
            "importDwgRuntimeSha256": freecad["actualDraftImportDwgSha256"],
            "importDxfRuntimeSha256": freecad["actualDraftImportDxfSha256"],
            "inventoryReceiptSha256": sha256_bytes(inventory_bytes),
        },
        "route": {
            "operation": run_result["operation"],
            "dwgConversionPreference": run_result["dwg_conversion"],
            "importer": run_result["importer"],
            "importerBackend": run_result["importer_backend"],
            "entryToHandoff": inventory["owners"]["dwgEntry"],
            "dxfReadOwner": inventory["owners"]["dxfDispatch"],
            "converterArgv": converter_run["argv"],
            "converterExitCode": converter_run["returncode"],
            "converterSha256": converter_hash,
            "converterLibrarySha256": codec["installedLibrarySha256"],
            "converterSourceCommit": codec["binarySourceCommit"],
            "converterVersion": "No tool-version option is exposed: --version prints usage; -version selects the output DXF version. Pinned source commit and executable hash identify this binary.",
            "handoffPath": run_result["import_handoff"]["path"],
            "handoffDxfSha256": run_result["converted_dxf_sha256"],
            "returnedGeometry": run_result["line_endpoints"],
        },
        "importRuntime": {
            "freecadPlatform": freecad["platform"],
            "freecadCmdSha256": freecad["actualFreeCADCmdSha256"],
            "module": "Import.so",
            "moduleSha256": module_hash,
            "incrementalBuildProvenance": freecad["incrementalModuleProvenance"],
            "linkedDependencies": dependencies,
            "linkedLibdxfrwDependencies": direct_libdxfrw_dependencies,
            "demangledSymbolScanMatches": symbol_matches,
            "undefinedSymbolScanMatches": undefined_matches,
            "nmUndefinedSha256": sha256_bytes(undefined),
            "nmAllSha256": sha256_bytes(all_symbols),
            "sourceFiles": source_evidence,
        },
        "disposition": {
            "cxxConsumer": False,
            "indirectConverterWorkflow": True,
            "workflowGate": "P8-D5 FreeCAD DWG import workflow",
            "abiCredit": False,
        },
        "limits": [
            "One pinned FreeCAD revision, patched source set, incremental headless Import module, and DWG open profile.",
            "The module was loaded and used by the recorded headless application run; this is not a clean FreeCAD application build.",
            "The selected converter is built from libdxfrw, so FreeCAD's workflow depends on its CLI and DXF output contract, not directly on libdxfrw C++ declarations or binary ABI.",
            "Other FreeCAD revisions, converter providers, import/export modes, platforms, GUI behavior, and native CAD fidelity remain outside this disposition.",
        ],
    }
    if direct_libdxfrw_dependencies or symbol_matches or undefined_matches or any(
            item["directLibdxfrwTokens"] for item in source_evidence):
        raise ValueError("direct libdxfrw evidence found; no-direct-link disposition is invalid")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "receipt": str(args.output),
        "moduleSha256": module_hash,
        "converterSha256": converter_hash,
        "dependencies": len(dependencies),
        "directLibdxfrwDependencies": len(direct_libdxfrw_dependencies),
        "directLibdxfrwSymbols": len(symbol_matches),
        "directLibdxfrwUndefinedSymbols": len(undefined_matches),
        "sourceFilesVerified": len(source_evidence),
        "sourceDirectLibdxfrwTokens": 0,
    }, indent=2))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError,
            RuntimeError) as error:
        print("FreeCAD direct-link audit: " + str(error), file=sys.stderr)
        sys.exit(2)
