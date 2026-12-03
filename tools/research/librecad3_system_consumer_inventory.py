#!/usr/bin/env python3
"""Capture one exact LibreCAD_3 system-libdxfrw consumer profile.

Read-only inventory. It validates the configured provider against its build
receipt, reads generated CMake/Ninja metadata, and maps the persistence adapter
to the installed DRW interface. It does not build, run tests, or claim ABI,
runtime, file-fidelity, or full-application compatibility.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shlex
import shutil
import stat
import subprocess
import sys
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path

from librecad_bundled_consumer_inventory import interface_methods, line_of, overrides, strip_comments


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def git(root: Path, *args: str) -> bytes:
    return subprocess.check_output(["git", "-C", str(root), *args])


def run(command: list[str], *, cwd: Path | None = None) -> bytes:
    return subprocess.check_output(command, cwd=cwd)


def parse_cache(path: Path) -> dict[str, str]:
    result: dict[str, str] = {}
    for line in path.read_text(errors="replace").splitlines():
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        result[key.split(":", 1)[0]] = value
    return result


def file_hash(path: Path) -> str:
    return digest(path.read_bytes())


def file_state(path: Path, root: Path) -> dict[str, object]:
    rel = path.relative_to(root).as_posix()
    try:
        st = path.lstat()
    except FileNotFoundError:
        return {"path": rel, "state": "missing"}
    record: dict[str, object] = {
        "path": rel,
        "mode": oct(stat.S_IMODE(st.st_mode)),
        "size": st.st_size,
    }
    if stat.S_ISLNK(st.st_mode):
        record["symlinkTarget"] = os.readlink(path)
        record["sha256"] = digest(os.readlink(path).encode())
    elif stat.S_ISREG(st.st_mode):
        record["sha256"] = file_hash(path)
    else:
        record["state"] = "non-regular"
    return record


def source_files(root: Path, paths: list[str]) -> list[dict[str, object]]:
    return [file_state(root / item, root) for item in sorted(set(paths))]


def command_record(command: str, kind: str) -> dict[str, object]:
    args = shlex.split(command)
    definitions = sorted(arg[2:] for arg in args if arg.startswith("-D"))
    include_paths = []
    for index, arg in enumerate(args):
        if arg == "-I" and index + 1 < len(args):
            include_paths.append(args[index + 1])
        elif arg.startswith("-I") and len(arg) > 2:
            include_paths.append(arg[2:])
        elif arg == "-isystem" and index + 1 < len(args):
            include_paths.append(args[index + 1])
        elif arg.startswith("-isystem") and len(arg) > len("-isystem"):
            include_paths.append(arg[len("-isystem"):])
    return {
        "kind": kind,
        "command": command,
        "commandSha256": digest(command.encode()),
        "definitions": definitions,
        "cxxStandard": next((arg for arg in args if arg.startswith("-std=")), None),
        "architecture": next((args[i + 1] for i, arg in enumerate(args[:-1]) if arg == "-arch"), None),
        "includePaths": include_paths,
    }


def locate_api_owners(api_headers: list[Path], sdk_root: Path, type_names: set[str]) -> dict[str, list[dict[str, object]]]:
    owners: dict[str, list[dict[str, object]]] = defaultdict(list)
    for header in api_headers:
        text = strip_comments(header.read_text(errors="replace"))
        for name in sorted(type_names):
            match = re.search(
                rf"\b(?:class|struct|enum(?:\s+class)?|using|typedef)\b[^;{{}}]*\b{re.escape(name)}\b",
                text,
            )
            if match:
                owners[name].append({
                    "header": header.relative_to(sdk_root).as_posix(),
                    "declarationLine": line_of(text, match.start()),
                })
    return owners


def method_matches(clean_source: str) -> list[re.Match[str]]:
    return list(re.finditer(r"\bDXFimpl::([A-Za-z_]\w*)\s*\(([^)]*)\)", clean_source))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--consumer-root", type=Path, required=True)
    parser.add_argument("--build-root", type=Path, required=True)
    parser.add_argument("--sdk-root", type=Path, required=True)
    parser.add_argument("--provider-source", type=Path, required=True)
    parser.add_argument("--provider-json", type=Path, required=True)
    parser.add_argument("--provider-binding", type=Path, required=True)
    parser.add_argument("--patch-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    consumer = args.consumer_root.resolve()
    build = args.build_root.resolve()
    sdk = args.sdk_root.resolve()
    provider_source = args.provider_source.resolve()
    provider_json = args.provider_json.resolve()
    binding_path = args.provider_binding.resolve()
    patch_root = args.patch_root.resolve()
    output = args.output.resolve()

    adapter_header = consumer / "persistence/libdxfrw/dxfimpl.h"
    adapter_source = consumer / "persistence/libdxfrw/dxfimpl.cpp"
    file_source = consumer / "persistence/file.cpp"
    file_header = consumer / "persistence/file.h"
    persistence_cmake = consumer / "persistence/CMakeLists.txt"
    find_module = consumer / "persistence/cmake/Findlibdxfrw.cmake"
    cache_path = build / "CMakeCache.txt"
    ninja_path = build / "build.ninja"
    compile_db_path = build / "compile_commands.json"
    required = [adapter_header, adapter_source, file_source, file_header,
                persistence_cmake, find_module, cache_path, ninja_path,
                compile_db_path, provider_json, binding_path]
    missing = [str(path) for path in required if not path.is_file()]
    if missing:
        raise SystemExit("required inventory input is missing: " + ", ".join(missing))

    provider = json.loads(provider_json.read_text())
    binding = json.loads(binding_path.read_text())
    provider_sha = file_hash(provider_json)
    if binding.get("sha256") != provider_sha:
        raise SystemExit("provider binding receipt does not match provider.json")
    if Path(binding.get("report", "")).resolve() != provider_json:
        raise SystemExit("provider binding receipt names a different provider report")

    base_source = consumer / "third_party/libdxfrw"
    base_revision = git(base_source, "rev-parse", "HEAD").decode().strip()
    if base_revision != provider.get("revision"):
        raise SystemExit("LibreCAD_3 libdxfrw gitlink worktree does not match the SDK provider base revision")
    source_expected = provider.get("source_sha256", {})
    patched_expected = provider.get("patched_source_sha256", {})
    sdk_expected = provider.get("sdk_sha256", {})
    source_actual = {rel: file_hash(base_source / rel) for rel in sorted(source_expected)
                     if (base_source / rel).is_file()}
    patched_actual = {rel: file_hash(provider_source / rel) for rel in sorted(patched_expected)
                      if (provider_source / rel).is_file()}
    sdk_actual = {rel: file_hash(sdk / rel) for rel in sorted(sdk_expected)
                  if (sdk / rel).is_file()}
    source_mismatches = sorted(rel for rel, value in source_expected.items()
                               if source_actual.get(rel) != value)
    patched_mismatches = sorted(rel for rel, value in patched_expected.items()
                                if patched_actual.get(rel) != value)
    sdk_mismatches = sorted(rel for rel, value in sdk_expected.items()
                            if sdk_actual.get(rel) != value)
    patch_actual = {name: file_hash(patch_root / name)
                    for name in provider.get("patches_sha256", {})
                    if (patch_root / name).is_file()}
    patch_mismatches = sorted(name for name, value in provider.get("patches_sha256", {}).items()
                              if patch_actual.get(name) != value)
    if source_mismatches or patched_mismatches or sdk_mismatches or patch_mismatches:
        raise SystemExit(json.dumps({
            "sourceMismatches": source_mismatches,
            "patchedSourceMismatches": patched_mismatches,
            "sdkMismatches": sdk_mismatches,
            "patchMismatches": patch_mismatches,
        }, indent=2))

    cache = parse_cache(cache_path)
    if Path(cache.get("CMAKE_HOME_DIRECTORY", "")).resolve() != consumer:
        raise SystemExit("CMake cache does not belong to --consumer-root")
    if cache.get("WITH_PERSISTENCE") != "ON":
        raise SystemExit("configured persistence target is not enabled")
    selected_include = Path(cache.get("LIBDXFRW_INCLUDE_DIR", "")).resolve()
    selected_library = Path(cache.get("LIBDXFRW_LIBRARY", "")).resolve()
    expected_include = (sdk / "include/libdxfrw").resolve()
    expected_library = (sdk / "lib/libdxfrw.a").resolve()
    if selected_include != expected_include or selected_library != expected_library:
        raise SystemExit("CMake cache provider paths differ from the pinned SDK")

    compiler = cache.get("CMAKE_CXX_COMPILER", "")
    compiler_version = run([compiler, "--version"]).decode(errors="replace").strip()
    compiler_id = cache.get("CMAKE_CXX_COMPILER_ID", "")
    compiler_version_number = cache.get("CMAKE_CXX_COMPILER_VERSION", "")
    compile_commands = json.loads(compile_db_path.read_text())
    ninja_commands = run(["ninja", "-C", str(build), "-t", "commands", "persistence"]).decode(errors="replace").splitlines()
    compile_command = next((line for line in ninja_commands
                            if "persistence/CMakeFiles/persistence.dir/libdxfrw/dxfimpl.cpp.o" in line
                            and " -c "+str(adapter_source) in line), None)
    link_command = next((line for line in ninja_commands
                         if "-o persistence/libpersistence.dylib" in line), None)
    if not compile_command or not link_command:
        raise SystemExit("generated Ninja metadata lacks the DXFimpl compile or persistence link command")
    compile_record = command_record(compile_command, "DXFimpl compile")
    link_record = command_record(link_command, "persistence shared-library link")
    if str(expected_include) not in compile_command or "-std=gnu++14" not in compile_command or "-arch arm64" not in compile_command:
        raise SystemExit("generated DXFimpl command does not select the expected include/C++14/arm64 profile")
    if str(expected_library) not in link_command:
        raise SystemExit("generated persistence link command does not select the expected archive")
    compile_entries = []
    for entry in compile_commands:
        if "persistence/CMakeFiles/persistence.dir/" in entry.get("output", ""):
            command = entry.get("command") or shlex.join(entry.get("arguments", []))
            compile_entries.append({
                "source": entry.get("file"),
                "output": entry.get("output"),
                "commandSha256": digest(command.encode()),
                "cxxStandard": next((arg for arg in shlex.split(command) if arg.startswith("-std=")), None),
                "usesSelectedInclude": str(expected_include) in command,
            })

    public_headers = [sdk / rel for rel in sorted(sdk_expected)
                      if rel.startswith("include/libdxfrw/") and rel.endswith(".h")]
    interface_header = sdk / "include/libdxfrw/drw_interface.h"
    if not interface_header.is_file():
        raise SystemExit("installed provider is missing drw_interface.h")
    interface_text = interface_header.read_text()
    adapter_header_text = adapter_header.read_text()
    adapter_source_text = adapter_source.read_text()
    clean_interface = strip_comments(interface_text)
    clean_header = strip_comments(adapter_header_text)
    clean_source = strip_comments(adapter_source_text)
    methods, callback_names = interface_methods(interface_text)
    adapter_overrides = overrides(adapter_header_text)
    callback_overrides = [item for item in adapter_overrides if item["name"] in callback_names]
    override_names = {str(item["name"]) for item in callback_overrides}
    missing_callbacks = sorted(callback_names - override_names)
    pure_names = sorted(name for name in callback_names if methods[name]["pureVirtual"])
    missing_pure = sorted(set(pure_names) - override_names)
    if missing_pure:
        raise SystemExit("DXFimpl omits pure DRW_Interface methods: " + ", ".join(missing_pure))

    definitions = method_matches(clean_source)
    definition_by_name: dict[str, list[re.Match[str]]] = defaultdict(list)
    for item in definitions:
        definition_by_name[item.group(1)].append(item)
    callback_records = []
    for item in sorted(callback_overrides, key=lambda record: str(record["name"])):
        name = str(item["name"])
        declaration = methods[name]
        signature = str(declaration["signature"])
        payload = re.search(r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:\*|&)?\s*data\b", signature)
        definition = definition_by_name.get(name, [])
        definition_line = line_of(clean_source, definition[0].start()) if definition else None
        members = []
        if definition:
            index = definitions.index(definition[0])
            start = definition[0].start()
            stop = definitions[index + 1].start() if index + 1 < len(definitions) else len(clean_source)
            segment = clean_source[start:stop]
            found: dict[tuple[str, str], dict[str, object]] = {}
            for access in re.finditer(r"\bdata\s*(?:\.|->)\s*([A-Za-z_]\w*)", segment):
                kind = "call" if segment[access.end():].lstrip().startswith("(") else "value_or_field"
                key = (access.group(1), kind)
                record = found.setdefault(key, {"member": key[0], "kind": key[1], "count": 0, "lines": []})
                record["count"] = int(record["count"]) + 1
                record["lines"].append(line_of(clean_source, start + access.start()))
            members = sorted(found.values(), key=lambda entry: (str(entry["member"]), str(entry["kind"])))
        callback_records.append({
            "name": name,
            "interfaceSignature": signature,
            "interfaceLine": declaration["line"],
            "pureVirtual": declaration["pureVirtual"],
            "overrideLine": item["line"],
            "overrideSignature": item["signature"],
            "definitionFile": "persistence/libdxfrw/dxfimpl.cpp" if definition else "persistence/libdxfrw/dxfimpl.h",
            "definitionLine": definition_line,
            "payloadType": payload.group(1) if payload else None,
            "payloadTypeOwnerHeaders": [owner["header"] for owner in locate_api_owners(public_headers, sdk, {payload.group(1)}).get(payload.group(1), [])] if payload else [],
            "dataMemberExpressions": members,
        })

    api_types = sorted(set(re.findall(r"\bDRW_[A-Za-z0-9_]+\b", clean_header + "\n" + clean_source)))
    owners = locate_api_owners(public_headers, sdk, set(api_types))
    typed_var_pattern = re.compile(r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:[*&]\s*)?([A-Za-z_]\w*)\s*(?=;|=|\{|,|\)|\[)")
    typed_member_expressions: dict[tuple[str, str, str], dict[str, object]] = {}
    broad_data_expressions: dict[str, dict[str, object]] = {}
    for index, definition in enumerate(definitions):
        start = definition.start()
        stop = definitions[index + 1].start() if index + 1 < len(definitions) else len(clean_source)
        segment = clean_source[start:stop]
        variable_types: dict[str, set[str]] = defaultdict(set)
        for variable in typed_var_pattern.finditer(segment):
            variable_types[variable.group(2)].add(variable.group(1))
        for access in re.finditer(r"\b([A-Za-z_]\w*)\s*(?:\.|->)\s*([A-Za-z_]\w*)", segment):
            var, member = access.group(1), access.group(2)
            candidates = variable_types.get(var)
            if not candidates:
                continue
            kind = "call" if segment[access.end():].lstrip().startswith("(") else "value_or_field"
            key = (definition.group(1), var, member)
            record = typed_member_expressions.setdefault(key, {
                "method": key[0], "variable": var, "typeCandidates": [], "member": member,
                "kind": kind, "count": 0, "lines": [], "ownerHeaderCandidates": [],
            })
            record["typeCandidates"] = sorted(set(record["typeCandidates"]) | candidates)
            record["ownerHeaderCandidates"] = sorted(set(record["ownerHeaderCandidates"]) | {
                owner["header"] for type_name in candidates for owner in owners.get(type_name, [])
            })
            record["count"] = int(record["count"]) + 1
            record["lines"].append(line_of(clean_source, start + access.start()))
        for access in re.finditer(r"\bdata\s*(?:\.|->)\s*([A-Za-z_]\w*)", segment):
            member = access.group(1)
            item = broad_data_expressions.setdefault(member, {"member": member, "count": 0, "lines": []})
            item["count"] = int(item["count"]) + 1
            item["lines"].append(line_of(clean_source, start + access.start()))

    class_fields = []
    retained_drw_fields = []
    ownership_fields = []
    class_depth = 0
    dxFimpl_member_depth: int | None = None
    for number, line in enumerate(clean_header.splitlines(), 1):
        if dxFimpl_member_depth is None and re.search(r"\bclass\s+DXFimpl\b", line) and "{" in line:
            dxFimpl_member_depth = class_depth + 1
        member_scope = dxFimpl_member_depth is not None and class_depth == dxFimpl_member_depth and ";" in line and "(" not in line and ")" not in line and not line.lstrip().startswith("}")
        if member_scope:
            item = {"line": number, "text": line.strip()}
            class_fields.append(item)
            if re.search(r"\bDRW_[A-Za-z0-9_]+\b", line):
                retained_drw_fields.append(item)
            if re.search(r"shared_ptr|unique_ptr|_SPtr|\w+\s*\*", line):
                ownership_fields.append(item)
        class_depth += line.count("{") - line.count("}")
        if dxFimpl_member_depth is not None and class_depth < dxFimpl_member_depth:
            dxFimpl_member_depth = None
    file_text = file_source.read_text()
    clean_file = strip_comments(file_text)
    operations = {
        "fileOpen": [
            {"line": line_of(clean_file, m.start()), "statement": " ".join(m.group(0).split())}
            for m in re.finditer(r"DXFimpl\s+F\([^;]+;|dxfRW\s+R\([^;]+;|R\.read\(&F,\s*true\);|builder->execute\(\);", clean_file)
        ],
        "fileSave": [
            {"line": line_of(clean_file, m.start()), "statement": " ".join(m.group(0).split())}
            for m in re.finditer(r"DXFimpl\s+writer\([^;]*;|return\s+writer\.writeDXF\([^;]*;", clean_file)
        ],
    }
    writer_lifetime = [
        {"line": line_of(clean_source, m.start()), "statement": " ".join(m.group(0).split())}
        for m in re.finditer(r"dxfW\s*=\s*new\s+dxfRW\([^;]*;|delete\s+dxfW\s*;|dxfW->write\([^;]*;", clean_source)
    ]
    include_records = []
    for path in (adapter_header, adapter_source):
        for number, line in enumerate(path.read_text().splitlines(), 1):
            match = re.match(r"\s*#\s*include\s*([<\"])([^>\"]+)[>\"]", line)
            if not match:
                continue
            include_name = match.group(2)
            provider_header = next((item for item in public_headers if item.name == Path(include_name).name), None)
            include_records.append({
                "source": path.relative_to(consumer).as_posix(),
                "line": number,
                "include": line.strip(),
                "installedProviderHeader": provider_header.relative_to(sdk).as_posix() if provider_header else None,
                "installedProviderHeaderSha256": file_hash(provider_header) if provider_header else None,
            })

    status_raw = git(consumer, "status", "--porcelain=v2", "-z", "--branch")
    tracked_paths = git(consumer, "diff", "--name-only", "-z", "HEAD").decode(errors="replace").split("\0")
    untracked_paths = git(consumer, "ls-files", "--others", "--exclude-standard", "-z").decode(errors="replace").split("\0")
    dirty_paths = [item for item in tracked_paths + untracked_paths if item]
    dirty_manifest = source_files(consumer, dirty_paths)
    staged_diff = git(consumer, "diff", "--cached", "--binary", "HEAD")
    unstaged_diff = git(consumer, "diff", "--binary")
    head = git(consumer, "rev-parse", "HEAD").decode().strip()
    head_tree = git(consumer, "rev-parse", "HEAD^{tree}").decode().strip()
    submodule_path = consumer / "third_party/libdxfrw"
    index_gitlink = git(consumer, "ls-files", "-s", "--", "third_party/libdxfrw").decode(errors="replace").strip()
    submodule_head = git(submodule_path, "rev-parse", "HEAD").decode().strip()
    submodule_status_raw = git(submodule_path, "status", "--porcelain=v2")
    submodule_tree = git(submodule_path, "rev-parse", "HEAD^{tree}").decode().strip()

    adapter_refs = []
    for path in (adapter_header, adapter_source, file_header, file_source, persistence_cmake, find_module):
        adapter_refs.append({"path": path.relative_to(consumer).as_posix(), "sha256": file_hash(path)})
    cmake_lines = {
        "persistenceCMake": [
            {"line": number, "text": line.strip()}
            for number, line in enumerate(persistence_cmake.read_text().splitlines(), 1)
            if re.search(r"find_package\(libdxfrw|add_library\(persistence|target_link_libraries\(persistence", line)
        ],
        "findModule": [
            {"line": number, "text": line.strip()}
            for number, line in enumerate(find_module.read_text().splitlines(), 1)
            if re.search(r"IMPORTED|INTERFACE_(INCLUDE|LINK)|target_(include_directories|link_libraries)|LIBDXFRW_(INCLUDE|LIBRARY)", line)
        ],
    }

    lipo = shutil.which("lipo")
    architecture = run([lipo, "-info", str(expected_library)]).decode(errors="replace").strip() if lipo else None
    file_description = run(["file", str(expected_library)]).decode(errors="replace").strip()
    archive_sha = file_hash(expected_library)
    if provider.get("sdk_sha256", {}).get("lib/libdxfrw.a") != archive_sha:
        raise SystemExit("resolved provider archive digest differs from provider receipt")

    result = {
        "schemaVersion": 1,
        "evidenceKind": "librecad3-system-consumer-contract-inventory",
        "capturedUtc": datetime.now(timezone.utc).isoformat(),
        "scope": {
            "claim": "One configured LibreCAD_3 persistence target resolves and compiles against this exact staged arm64 system libdxfrw SDK according to generated CMake/Ninja metadata.",
            "excludedClaims": ["successful application build", "runtime behavior", "DXF/DWG fidelity", "binary ABI or object-layout compatibility", "GUI/rendering workflow", "supported release status"],
        },
        "consumer": {
            "root": str(consumer),
            "head": head,
            "headTree": head_tree,
            "statusRecordCount": len([item for item in status_raw.split(b"\0") if item]),
            "statusSha256": digest(status_raw),
            "stagedDiffSha256": digest(staged_diff),
            "unstagedDiffSha256": digest(unstaged_diff),
            "trackedAndUntrackedDirtyFiles": dirty_manifest,
            "dirtyFileCount": len(dirty_manifest),
            "submodule": {
                "path": "third_party/libdxfrw",
                "indexGitlinkRecord": index_gitlink,
                "worktreeHead": submodule_head,
                "worktreeTree": submodule_tree,
                "worktreeStatusSha256": digest(submodule_status_raw),
                "worktreeStatus": submodule_status_raw.decode(errors="replace").splitlines(),
                "note": "The gitlink and checked-out submodule are recorded separately from the installed provider selected below.",
            },
            "adapterInputs": adapter_refs,
        },
        "configuration": {
            "buildRoot": str(build),
            "generator": cache.get("CMAKE_GENERATOR"),
            "buildType": cache.get("CMAKE_BUILD_TYPE"),
            "compiler": compiler,
            "compilerId": compiler_id or "AppleClang (inferred from compiler --version)",
            "compilerVersion": compiler_version_number or compiler_version.splitlines()[0],
            "compilerVersionOutput": compiler_version.splitlines()[:4],
            "cxxStandardFromActualCompileCommand": compile_record["cxxStandard"],
            "architectureFromActualCompileCommand": compile_record["architecture"],
            "persistenceEnabled": cache.get("WITH_PERSISTENCE"),
            "libOpenCadEnabled": cache.get("WITH_LIBOPENCAD"),
            "cmakeCacheSha256": file_hash(cache_path),
            "buildNinjaSha256": file_hash(ninja_path),
            "compileCommandsSha256": file_hash(compile_db_path),
            "persistenceCompileCommands": compile_entries,
            "generatedCommands": [compile_record, link_record],
            "cmakeSourceEvidence": cmake_lines,
        },
        "provider": {
            "packageResolution": "CMakeCache exact paths plus generated DXFimpl compile and persistence link commands",
            "providerReceipt": str(provider_json),
            "providerReceiptSha256": provider_sha,
            "bindingReceipt": str(binding_path),
            "bindingReceiptSha256": file_hash(binding_path),
            "bindingOutputsVerified": binding.get("outputs_verified"),
            "evidenceKind": provider.get("evidence_kind"),
            "platform": provider.get("platform"),
            "acceptedForReleaseOrPlatform": provider.get("phase_or_platform_accepted"),
            "linkage": provider.get("linkage"),
            "baseRevision": provider.get("revision"),
            "sourceFileCount": len(source_expected),
            "baseSourceHashesMatched": len(source_expected) - len(source_mismatches),
            "patchedSourceHashesMatched": len(patched_expected) - len(patched_mismatches),
            "sdkOutputHashesMatched": len(sdk_expected) - len(sdk_mismatches),
            "patchHashesMatched": len(patch_actual) - len(patch_mismatches),
            "patches": provider.get("patches_sha256"),
            "includePath": str(selected_include),
            "libraryPath": str(selected_library),
            "librarySha256": archive_sha,
            "libraryArchitecture": architecture,
            "libraryFileDescription": file_description,
            "installedPublicHeaders": [
                {"path": path.relative_to(sdk).as_posix(), "sha256": file_hash(path)}
                for path in public_headers
            ],
            "findPackageImportTarget": "libdxfrw::libdxfrw (INTERFACE IMPORTED)",
        },
        "adapterContract": {
            "class": "lc::persistence::DXFimpl",
            "base": "DRW_Interface",
            "interfaceHeader": "include/libdxfrw/drw_interface.h",
            "interfaceCallbackCount": len(callback_names),
            "pureCallbackCount": len(pure_names),
            "overrideCount": len(override_names & callback_names),
            "missingPureCallbacks": missing_pure,
            "callbacksWithoutOverride": missing_callbacks,
            "callbacks": callback_records,
            "distinctDrwTypeTokens": len(api_types),
            "drwTypeOwnerMap": owners,
            "unmappedDrwTypes": sorted(set(api_types) - set(owners)),
            "typedDrwObjectMemberExpressionCount": sum(int(item["count"]) for item in typed_member_expressions.values()),
            "typedDrwObjectMemberExpressions": sorted(typed_member_expressions.values(), key=lambda item: (str(item["method"]), str(item["variable"]), str(item["member"]))),
            "broadDataIdentifierExpressions": sorted(broad_data_expressions.values(), key=lambda item: str(item["member"])),
            "classMemberFields": class_fields,
            "retainedDrwValueFields": retained_drw_fields,
            "ownershipPointerFields": ownership_fields,
            "includes": include_records,
            "ownershipAndLifetimeObservations": {
                "read": "File::open constructs DXFimpl and dxfRW R as local objects, calls R.read(&F, true), then invokes builder->execute(); callback arguments are const DRW references/pointers and carry no ownership transfer in their signatures.",
                "write": "File::save constructs DXFimpl as a local object and calls writeDXF; DXFimpl::writeDXF allocates dxfRW into dxfW, writes, and has a source-level delete dxfW cleanup site. These are observations, not an exception-safety audit.",
                "fileOpenSourceStatements": operations["fileOpen"],
                "fileSaveSourceStatements": operations["fileSave"],
                "writerSourceStatements": writer_lifetime,
            },
            "limits": "The lexical member map is source navigation evidence. It does not prove all fields are semantically consumed, object layout, ABI compatibility, runtime callback order, or output fidelity.",
        },
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "output": str(output),
        "outputSha256": file_hash(output),
        "librecadHead": head,
        "dirtyFileCount": len(dirty_manifest),
        "gitlink": index_gitlink,
        "providerRevision": provider.get("revision"),
        "archiveSha256": archive_sha,
        "callbacks": len(callback_names),
        "pureCallbacks": len(pure_names),
        "overrides": len(override_names & callback_names),
        "typedMemberExpressions": result["adapterContract"]["typedDrwObjectMemberExpressionCount"],
        "ninjaCommands": [compile_record["commandSha256"], link_record["commandSha256"]],
    }, indent=2))


if __name__ == "__main__":
    main()
