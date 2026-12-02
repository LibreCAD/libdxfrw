#!/usr/bin/env python3
"""Capture a source/configuration inventory for LibreCAD's bundled libdxfrw.

This is a read-only inventory. It does not build LibreCAD, run tests, or claim
runtime/ABI qualification. Paths and build directories are supplied explicitly
so the capture can be reproduced against another pinned checkout.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shlex
import subprocess
from collections import Counter, defaultdict
from pathlib import Path


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def git(root: Path, *args: str) -> bytes:
    return subprocess.check_output(["git", "-C", str(root), *args])


def file_record(path: Path, root: Path) -> dict[str, str]:
    return {
        "path": path.relative_to(root).as_posix(),
        "sha256": sha256(path.read_bytes()),
    }


def parse_cache(path: Path) -> dict[str, str]:
    result: dict[str, str] = {}
    for line in path.read_text(errors="replace").splitlines():
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        result[key.split(":", 1)[0]] = value
    return result


def cmake_list(path: Path, variable: str) -> list[Path]:
    source = path.read_text()
    match = re.search(
        rf"(?ms)^set\(\s*{re.escape(variable)}\s*(.*?)^\)", source
    )
    if not match:
        raise ValueError(f"CMake list {variable} is absent from {path}")
    entries = re.findall(r'"([^"]+)"', match.group(1))
    return [
        (path.parent / value.replace("${CMAKE_CURRENT_LIST_DIR}/", "")).resolve()
        for value in entries
    ]


def strip_comments(source: str) -> str:
    comment = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)

    def preserve_lines(match: re.Match[str]) -> str:
        return "\n" * match.group(0).count("\n")

    return comment.sub(preserve_lines, source)


def line_of(source: str, offset: int) -> int:
    return source.count("\n", 0, offset) + 1


def interface_methods(source: str) -> tuple[dict[str, dict[str, object]], set[str]]:
    clean = strip_comments(source)
    declarations: dict[str, dict[str, object]] = {}
    for match in re.finditer(r"\bvirtual\b([^;{}]*?)(?:;|\{)", clean, re.S):
        signature = " ".join(match.group(1).split())
        names = re.findall(r"(~?[A-Za-z_]\w*)\s*\([^()]*\)", signature)
        if not names:
            continue
        name = names[-1]
        declarations[name] = {
            "signature": signature,
            "line": line_of(clean, match.start()),
            "pureVirtual": bool(re.search(r"=\s*0\s*$", signature)),
        }
    callback_names = {name for name in declarations if name != "~DRW_Interface"}
    return declarations, callback_names


def overrides(source: str) -> list[dict[str, object]]:
    clean = strip_comments(source)
    pattern = re.compile(
        r"(?P<signature>[^;{}]+?\b(?P<name>[A-Za-z_]\w*)\s*"
        r"\([^;{}]*\)\s*(?:const\s*)?)\s*override\s*(?=;|\{)",
        re.S,
    )
    result = []
    for match in pattern.finditer(clean):
        result.append(
            {
                "name": match.group("name"),
                "signature": " ".join(match.group("signature").split()),
                "line": line_of(clean, match.start()),
                "inline": bool(re.match(r"\s*\{", clean[match.end() :])),
            }
        )
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--consumer-root", type=Path, required=True)
    parser.add_argument("--build-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    consumer = args.consumer_root.resolve()
    build = args.build_root.resolve()
    bundle = consumer / "libraries/libdxfrw"
    filter_header = consumer / "librecad/src/lib/filters/rs_filterdxfrw.h"
    filter_source = consumer / "librecad/src/lib/filters/rs_filterdxfrw.cpp"
    interface_header = bundle / "src/drw_interface.h"
    source_manifest = bundle / "libdxfrw_sources.cmake"
    cache_path = build / "CMakeCache.txt"
    compile_db_path = build / "compile_commands.json"
    for required in (filter_header, filter_source, interface_header, source_manifest,
                     cache_path, compile_db_path):
        if not required.is_file():
            raise SystemExit(f"required inventory input is missing: {required}")

    public_headers = cmake_list(source_manifest, "LIBDXFRW_PUBLIC_HEADERS")
    private_headers = cmake_list(source_manifest, "LIBDXFRW_PRIVATE_HEADERS")
    sources = cmake_list(source_manifest, "LIBDXFRW_SOURCES")
    provider_files = sorted(set(public_headers + private_headers + sources))
    manifest_files = [source_manifest, consumer / "CMakeLists.txt"]
    missing = [str(path) for path in provider_files + manifest_files if not path.is_file()]
    if missing:
        raise SystemExit("provider manifest references missing files: " + ", ".join(missing))

    cache = parse_cache(cache_path)
    if Path(cache.get("CMAKE_HOME_DIRECTORY", "")).resolve() != consumer:
        raise SystemExit("CMake cache was not configured from --consumer-root")
    compile_db = json.loads(compile_db_path.read_text())
    bundle_source_prefix = str((bundle / "src").resolve()) + "/"
    compile_entries = []
    filter_entries = []
    bundle_entries = []
    for entry in compile_db:
        source_path = Path(entry["file"]).resolve()
        command = entry.get("command") or shlex.join(entry["arguments"])
        output = entry.get("output", "")
        target = "librecad_filter_compile_check" if "librecad_filter_compile_check.dir" in output else (
            "librecad_lib" if "librecad_lib.dir" in output else "other"
        )
        command_args = entry.get("arguments") or shlex.split(command)
        definitions = sorted(arg[2:] for arg in command_args if arg.startswith("-D"))
        include_dirs = []
        for index, arg in enumerate(command_args):
            if arg == "-I" and index + 1 < len(command_args):
                include_dirs.append(command_args[index + 1])
            elif arg.startswith("-I") and len(arg) > 2:
                include_dirs.append(arg[2:])
        record = {
            "source": str(source_path),
            "output": output,
            "target": target,
            "commandSha256": sha256(command.encode()),
            "definitions": definitions,
            "includeDirs": include_dirs,
            "cxx17": "-std=gnu++17" in command or "-std=c++17" in command,
            "dwgSupport": "-DDWGSUPPORT" in command,
            "usesBundledInclude": str((bundle / "src").resolve()) in command,
        }
        if source_path == filter_source.resolve():
            filter_entries.append(record)
        if str(source_path).startswith(bundle_source_prefix):
            bundle_entries.append(record)
        if target != "other" and (str(source_path).startswith(bundle_source_prefix)
                                  or source_path == filter_source.resolve()):
            compile_entries.append(record)
    if not bundle_entries or not filter_entries:
        raise SystemExit("compile database does not include the bundled provider and filter")

    api_headers = [path for path in public_headers if path.is_file()]
    header_text = filter_header.read_text()
    source_text = filter_source.read_text()
    interface_text = interface_header.read_text()
    clean_header = strip_comments(header_text)
    clean_source = strip_comments(source_text)
    base_methods, callback_names = interface_methods(interface_text)
    all_overrides = overrides(header_text)
    callback_overrides = [entry for entry in all_overrides if entry["name"] in callback_names]
    overridden_names = {str(entry["name"]) for entry in callback_overrides}
    pure_names = {
        name for name, entry in base_methods.items()
        if entry["pureVirtual"] and name in callback_names
    }
    pure_missing = sorted(pure_names - overridden_names)
    if pure_missing:
        raise SystemExit("filter lacks required pure callbacks: " + ", ".join(pure_missing))

    api_types = sorted(set(re.findall(r"\bDRW_[A-Za-z0-9_]+\b", clean_header + "\n" + clean_source)))
    owners: dict[str, list[dict[str, object]]] = defaultdict(list)
    for name in api_types:
        declaration = re.compile(
            rf"\b(?:class|struct|enum(?:\s+class)?|using|typedef)\b[^;{{}}]*\b{re.escape(name)}\b"
        )
        for header in api_headers:
            text = header.read_text()
            match = declaration.search(strip_comments(text))
            if match:
                owners[name].append(
                    {"header": header.relative_to(bundle).as_posix(),
                     "declarationLine": line_of(strip_comments(text), match.start())}
                )
    unmapped_types = sorted(set(api_types) - set(owners))

    access_pattern = re.compile(r"\bdata\s*(?P<op>\.|->)\s*(?P<name>[A-Za-z_]\w*)")
    accesses: dict[tuple[str, str], dict[str, object]] = {}
    for match in access_pattern.finditer(clean_source):
        following = clean_source[match.end() :].lstrip()
        kind = "call" if following.startswith("(") else "value_or_field"
        key = (match.group("name"), kind)
        item = accesses.setdefault(
            key, {"name": key[0], "kind": key[1], "count": 0, "lines": []}
        )
        item["count"] = int(item["count"]) + 1
        item["lines"].append(line_of(clean_source, match.start()))
    member_owners: dict[tuple[str, str], list[str]] = {}
    for key in accesses:
        name = key[0]
        member_owners[key] = [
            header.relative_to(bundle).as_posix()
            for header in api_headers
            if re.search(rf"\b{re.escape(name)}\b", strip_comments(header.read_text()))
        ]

    definitions: dict[str, int] = {}
    method_matches = list(re.finditer(
        r"\bRS_FilterDXFRW::([A-Za-z_]\w*)\s*\(([^)]*)\)", clean_source
    ))
    method_positions: dict[str, tuple[int, str | None]] = {}
    for index, match in enumerate(method_matches):
        name = match.group(1)
        definitions.setdefault(name, line_of(clean_source, match.start()))
        parameter = re.search(
            r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:\*|&)\s*data\b",
            match.group(2),
        )
        if parameter:
            method_positions.setdefault(name, (index, parameter.group(1)))
    for callback in callback_overrides:
        callback["definitionLine"] = definitions.get(str(callback["name"]))
        callback["definitionFile"] = (
            filter_source.relative_to(consumer).as_posix()
            if callback["definitionLine"] is not None
            else filter_header.relative_to(consumer).as_posix()
        )
    typed_callback_data = []
    for callback in callback_overrides:
        name = str(callback["name"])
        signature_type = re.search(
            r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:\*|&)\s*data\b",
            str(callback["signature"]),
        )
        position = method_positions.get(name)
        if signature_type is None or position is None:
            continue
        index, definition_type = position
        start = method_matches[index].start()
        stop = method_matches[index + 1].start() if index + 1 < len(method_matches) else len(clean_source)
        body = clean_source[start:stop]
        members: dict[tuple[str, str], dict[str, object]] = {}
        for access in re.finditer(r"\bdata\s*(?P<op>\.|->)\s*(?P<name>[A-Za-z_]\w*)", body):
            kind = "call" if body[access.end():].lstrip().startswith("(") else "value_or_field"
            key = (access.group("name"), kind)
            item = members.setdefault(key, {"name": key[0], "kind": key[1], "count": 0, "lines": []})
            item["count"] = int(item["count"]) + 1
            item["lines"].append(line_of(clean_source, start + access.start()))
        typed_callback_data.append({
            "callback": name,
            "dataType": str(signature_type.group(1)),
            "definitionParameterType": definition_type,
            "definitionLine": callback["definitionLine"],
            "memberExpressions": sorted(members.values(), key=lambda item: (str(item["name"]), str(item["kind"]))),
        })

    # Also inventory member access on every lexically typed DRW_* variable in
    # each adapter method, including locally constructed writer payloads.
    drw_variable_pattern = re.compile(
        r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:[*&]\s*)?"
        r"([A-Za-z_]\w*)\s*(?=;|=|\{|,|\)|\[)"
    )
    typed_object_accesses: dict[tuple[str, str, str, str, tuple[str, ...]], dict[str, object]] = {}
    for index, method in enumerate(method_matches):
        stop = method_matches[index + 1].start() if index + 1 < len(method_matches) else len(clean_source)
        segment = clean_source[method.start():stop]
        start_line = line_of(clean_source, method.start())
        variable_types: dict[str, set[str]] = defaultdict(set)
        for variable in drw_variable_pattern.finditer(segment):
            variable_types[variable.group(2)].add(variable.group(1))
        for access in re.finditer(
            r"\b([A-Za-z_]\w*)\s*(?P<op>\.|->)\s*([A-Za-z_]\w*)", segment
        ):
            variable_name, member_name = access.group(1), access.group(3)
            candidates = variable_types.get(variable_name)
            if not candidates:
                continue
            kind = "call" if segment[access.end():].lstrip().startswith("(") else "value_or_field"
            type_tuple = tuple(sorted(candidates))
            key = (method.group(1), variable_name, member_name, kind, type_tuple)
            item = typed_object_accesses.setdefault(key, {
                "method": method.group(1), "variable": variable_name,
                "typeCandidates": list(type_tuple), "member": member_name,
                "kind": kind, "count": 0, "lines": [],
                "ownerHeaderCandidates": sorted({
                    owner["header"] for type_name in type_tuple
                    for owner in owners.get(type_name, [])
                }),
            })
            item["count"] = int(item["count"]) + 1
            item["lines"].append(start_line + line_of(segment, access.start()) - 1)

    cache_hash = sha256(cache_path.read_bytes())
    compile_db_hash = sha256(compile_db_path.read_bytes())
    archive_link = build / "CMakeFiles/librecad_lib.dir/link.txt"
    application_link = build / "CMakeFiles/librecad.dir/link.txt"
    link_records = {}
    for name, path in (("librecad_lib", archive_link), ("librecad", application_link)):
        if path.is_file():
            command = path.read_text().strip()
            if name == "librecad_lib":
                output_match = re.search(r"\bar\s+\w+\s+([^\s]+librecad_lib\.a)", command)
            else:
                output_match = re.search(r"(?:^|\s)-o\s+([^\s]+)", command)
            link_records[name] = {
                "commandSha256": sha256(command.encode()),
                "commandFileSha256": sha256(path.read_bytes()),
                "outputPath": str((build / output_match.group(1)).resolve()) if output_match else None,
                "referencesBundledArchive": "liblibrecad_lib.a" in command,
            }
    provider_include_dirs = sorted({
        path for entry in filter_entries for path in entry["includeDirs"]
        if "/libraries/libdxfrw/" in path
    })
    system_libdxfrw_include_dirs = sorted({
        path for entry in filter_entries for path in entry["includeDirs"]
        if "/include/libdxfrw" in path and "/libraries/libdxfrw/" not in path
    })
    full_status = git(consumer, "status", "--porcelain=v2", "--untracked-files=all")
    staged_diff = git(consumer, "diff", "--cached", "--binary")
    tracked_diff = git(consumer, "diff", "HEAD", "--binary")
    bundle_status = git(consumer, "status", "--porcelain=v2", "--untracked-files=all",
                        "--", "libraries/libdxfrw")
    bundle_diff = git(consumer, "diff", "HEAD", "--binary", "--", "libraries/libdxfrw")
    tracked_dirty_paths = git(consumer, "diff", "--name-only", "HEAD").decode().splitlines()
    scoped_dirty_paths = [path for path in tracked_dirty_paths if path in {
        "librecad/src/lib/filters/rs_filterdxfrw.cpp",
        "librecad/src/lib/filters/rs_filterdxfrw.h",
        "CMakeLists.txt",
        "libraries/libdxfrw/libdxfrw_sources.cmake",
    }]
    relevant_files = [filter_header, filter_source, source_manifest, consumer / "CMakeLists.txt"] + provider_files

    def parse_cmake_assignment(name: str) -> str | None:
        match = re.search(rf"(?m)^set\s*\(\s*{re.escape(name)}\s+([^\s)]+)",
                          (consumer / "CMakeLists.txt").read_text())
        return match.group(1).strip('"') if match else None

    import_text = re.search(r"bool canImport\b.*?\n  }", header_text, re.S)
    export_text = re.search(r"bool canExport\b.*?\n  }", header_text, re.S)
    operation_lines = {}
    for method in ("canImport", "canExport", "fileImport", "fileExport",
                   "writeHeader", "writeBlocks", "writeEntities"):
        declaration = re.search(rf"\b{method}\s*\(", clean_header)
        definition = re.search(rf"\bRS_FilterDXFRW::{method}\s*\(", clean_source)
        operation_lines[method] = {
            "header": line_of(clean_header, declaration.start()) if declaration else None,
            "source": line_of(clean_source, definition.start()) if definition else None,
        }
    retained_drw_values = []
    for match in re.finditer(
        r"(?:std::[A-Za-z_][A-Za-z0-9_:<> ,]*|DRW::[A-Za-z_][A-Za-z0-9_:<>]*)\s+"
        r"(m_[A-Za-z0-9_]+)\s*(?:=[^;]*)?;", clean_header
    ):
        declaration = match.group(0).strip()
        if "DRW_" in declaration or "DRW::" in declaration:
            retained_drw_values.append({
                "declaration": declaration,
                "line": line_of(clean_header, match.start()),
            })

    try:
        compiler_version = subprocess.check_output(
            [cache.get("CMAKE_CXX_COMPILER", "c++"), "--version"], text=True,
            stderr=subprocess.STDOUT
        ).splitlines()[0]
    except (OSError, subprocess.CalledProcessError, IndexError):
        compiler_version = "unavailable"

    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "date": "2026-12-02",
        "scope": "C0.2 LibreCAD bundled-provider source/configuration contract inventory; not a binary ABI or runtime qualification.",
        "reproduction": {
            "command": "python3 tools/research/librecad_bundled_consumer_inventory.py --consumer-root /Users/dli/dev/LibreCAD --build-root /private/tmp/librecad-bundled-contract-cmake --output docs/research/p0-cxx14-librecad-bundled-consumer-contract-2026-12-02.json",
            "cmakeConfigure": "cmake -S /Users/dli/dev/LibreCAD -B /private/tmp/librecad-bundled-contract-cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        },
        "consumer": {
            "repository": "LibreCAD",
            "root": str(consumer),
            "branch": git(consumer, "symbolic-ref", "--short", "HEAD").decode().strip(),
            "commit": git(consumer, "rev-parse", "HEAD").decode().strip(),
            "tree": git(consumer, "rev-parse", "HEAD^{tree}").decode().strip(),
            "treeState": {
                "trackedDiffSha256": sha256(tracked_diff),
                "stagedDiffSha256": sha256(staged_diff),
                "statusSha256": sha256(full_status),
                "statusLineCount": len(full_status.splitlines()),
                "scopedTrackedDirtyPaths": scoped_dirty_paths,
                "filterHeaderSha256": sha256(filter_header.read_bytes()),
                "filterSourceSha256": sha256(filter_source.read_bytes()),
            },
        },
        "provider": {
            "selection": "in-tree bundled source files compiled into LibreCAD's static librecad_lib target",
            "bundledTree": git(consumer, "rev-parse", "HEAD:libraries/libdxfrw").decode().strip(),
            "bundleTrackedDiffSha256": sha256(bundle_diff),
            "bundleStatusSha256": sha256(bundle_status),
            "manifest": file_record(source_manifest, consumer),
            "inputs": [file_record(path, consumer) for path in relevant_files],
            "inputCounts": {
                "sources": len(sources), "privateHeaders": len(private_headers),
                "publicHeaders": len(public_headers), "allFiles": len(provider_files),
            },
            "publicHeaders": [file_record(path, consumer) for path in public_headers],
            "untrackedManifestInputs": [
                path.relative_to(consumer).as_posix() for path in provider_files
                if git(consumer, "ls-files", "--others", "--exclude-standard", "--",
                       path.relative_to(consumer).as_posix()).strip()
            ],
        },
        "buildConfiguration": {
            "buildRoot": str(build),
            "cacheSha256": cache_hash,
            "compileCommandsSha256": compile_db_hash,
            "generator": cache.get("CMAKE_GENERATOR"),
            "buildType": cache.get("CMAKE_BUILD_TYPE"),
            "compiler": cache.get("CMAKE_CXX_COMPILER"),
            "compilerVersion": compiler_version,
            "projectCxxStandard": parse_cmake_assignment("CMAKE_CXX_STANDARD"),
            "projectCxxStandardRequired": parse_cmake_assignment("CMAKE_CXX_STANDARD_REQUIRED"),
            "buildTests": cache.get("BUILD_TESTS"),
            "selectedCacheEntries": {
                key: cache.get(key) for key in (
                    "CMAKE_BUILD_TYPE", "CMAKE_CXX_COMPILER", "CMAKE_GENERATOR",
                    "CMAKE_PREFIX_PATH", "BUILD_TESTS", "CMAKE_INSTALL_PREFIX"
                ) if key in cache
            },
            "providerIncludePaths": provider_include_dirs,
            "systemLibdxfrwIncludePaths": system_libdxfrw_include_dirs,
            "linkCommands": link_records,
            "mainLibraryTarget": {"name": "librecad_lib", "linkMode": "STATIC",
                                  "source": "CMakeLists.txt"},
            "applicationTarget": {"name": "librecad", "linkMode": "executable",
                                  "source": "CMakeLists.txt"},
            "compileEntryCount": len(compile_db),
            "bundledSourceCompileEntryCount": len(bundle_entries),
            "filterCompileEntries": filter_entries,
            "bundleCompileTargets": dict(Counter(entry["target"] for entry in bundle_entries)),
            "dwgSupport": all(entry["dwgSupport"] for entry in bundle_entries + filter_entries),
            "cxx17": all(entry["cxx17"] for entry in bundle_entries + filter_entries),
            "configuredOnly": True,
            "builtArtifact": None,
        },
        "apiContract": {
            "inheritance": "RS_FilterDXFRW publicly derives RS_FilterInterface and privately derives DRW_Interface.",
            "directLibdxfrwIncludes": [
                {"header": name, "line": line_of(header_text, match.start())}
                for match in re.finditer(r"^\s*#include\s+[\"<]([^\">]+)", header_text, re.M)
                for name in [match.group(1)]
                if name in {"drw_interface.h", "libdxfrw.h", "libdwgr.h"}
            ],
            "interfaceCallbackCount": len(callback_names),
            "filterOverrideCount": len(callback_overrides),
            "pureVirtualCallbackCount": len(pure_names),
            "pureVirtualCallbacksMissing": pure_missing,
            "inheritedCallbacks": sorted(callback_names - overridden_names),
            "callbacks": sorted(callback_overrides, key=lambda entry: str(entry["name"])),
            "otherOverrides": [entry for entry in all_overrides if entry["name"] not in callback_names],
            "publicTypeTokens": api_types,
            "publicTypeOwners": dict(sorted(owners.items())),
            "unmappedTypeTokens": unmapped_types,
            "callbackDataMemberMap": typed_callback_data,
            "typedDrwObjectMemberExpressions": sorted(
                typed_object_accesses.values(),
                key=lambda item: (str(item["method"]), str(item["variable"]), str(item["member"]), str(item["kind"])),
            ),
            "dataIdentifierMemberExpressions": sorted(
                accesses.values(), key=lambda entry: (str(entry["name"]), str(entry["kind"]))
            ),
            "dataIdentifierOwnerHeaderCandidates": {
                f"{name}:{kind}": member_owners[(name, kind)]
                for name, kind in sorted(member_owners)
            },
            "memberInventoryLimit": "callbackDataMemberMap associates data.field/data->field expressions with the exact DRW callback parameter type. typedDrwObjectMemberExpressions also records member access on lexically DRW-typed locals and parameters in every adapter method; variable names reused with multiple DRW types in one method retain the candidate type set. These are source-level lexical inventories, not ABI/layout measurements.",
            "lifetimeBoundary": {
                "callbackContract": "DRW payload callbacks accept const references or const pointers; those signatures do not transfer ownership.",
                "readers": [
                    {"reader": "dwgR", "constructionLine": 4310, "readLine": 4315,
                     "lifetime": "fileImport owns the reader as a local variable while read(this, true) dispatches callbacks synchronously."},
                    {"reader": "dxfRW", "constructionLine": 4445, "readLines": [4463, 4466],
                     "cleanupLines": [4487, 4491],
                     "lifetime": "fileImport retains m_dxfR through read and pending dimension-style reference resolution, then deletes it on both failure and success paths."},
                ],
                "retainedDwgValueMembers": retained_drw_values,
                "scope": "The adapter retains the listed DRW values by value for later conversion. This source observation does not establish binary layout, thread safety, or application runtime behavior.",
            },
        },
        "operationContract": {
            "dwgSupportCompileDefinition": "DWGSUPPORT",
            "importFormatTokens": sorted(set(re.findall(r"RS2::(Format[A-Za-z0-9_]+)", import_text.group(0))) - {"FormatType"}) if import_text else [],
            "exportFormatTokens": sorted(set(re.findall(r"RS2::(Format[A-Za-z0-9_]+)", export_text.group(0))) - {"FormatType"}) if export_text else [],
            "sourceFunctionLines": operation_lines,
            "workflowEvidence": [
                "docs/research/p8-consumer-closed-bulge-dual-provider-2026-12-02.json",
                "docs/research/p8-consumer-hatch-deassociation-dual-provider-2026-12-02.json",
            ],
            "workflowEvidenceLimit": "Those selected workflow receipts pin their own historical candidates and are context only; they do not qualify this dirty LibreCAD tree or the present bundled build.",
        },
        "limits": [
            "CMake configure and compile-database generation succeeded; LibreCAD and libdxfrw were not built in this inventory.",
            "No application import/export was run against this exact dirty consumer tree.",
            "No binary ABI, class layout, native rendering, or full operation compatibility is established.",
            "Untracked files outside the explicit CMake provider manifest are not build inputs; full status is pinned by digest and all effective libdxfrw manifest inputs are individually hashed.",
        ],
    }
    if unmapped_types:
        raise SystemExit("unmapped DRW type tokens: " + ", ".join(unmapped_types))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "output": str(args.output),
        "providerFiles": len(provider_files),
        "publicHeaders": len(public_headers),
        "compiledProviderSources": len(bundle_entries),
        "interfaceCallbacks": len(callback_names),
        "overrides": len(callback_overrides),
        "pureCallbacks": len(pure_names),
        "dataAccessExpressions": sum(int(item["count"]) for item in accesses.values()),
        "typedCallbackMemberExpressions": sum(
            sum(int(item["count"]) for item in callback["memberExpressions"])
            for callback in typed_callback_data
        ),
        "typedDrwObjectMemberExpressions": sum(
            int(item["count"]) for item in typed_object_accesses.values()
        ),
        "unmappedTypes": unmapped_types,
    }, indent=2))


if __name__ == "__main__":
    main()
