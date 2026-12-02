#!/usr/bin/env python3
"""Inventory LibreCAD's resolved installed libdxfrw provider and API surface.

This is a read-only source/build inventory. It reads existing source archives,
CMake/Ninja metadata, package exports and installed artifacts; it does not build
LibreCAD or run tests and it makes no binary ABI or general runtime claim.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shlex
import subprocess
from collections import defaultdict
from pathlib import Path

from librecad_bundled_consumer_inventory import (
    interface_methods,
    line_of,
    strip_comments,
)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def parse_cache(path: Path) -> dict[str, str]:
    result: dict[str, str] = {}
    for line in path.read_text(errors="replace").splitlines():
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        result[key.split(":", 1)[0]] = value
    return result


def cmake_values(path: Path, keys: list[str]) -> dict[str, str]:
    values: dict[str, str] = {}
    lines = path.read_text(errors="replace").splitlines()
    for key in keys:
        found = [line.split("=", 1)[1] for line in lines if line.startswith(key + ":")]
        if len(found) != 1:
            raise SystemExit(f"expected one {key} entry in {path}, found {len(found)}")
        values[key] = found[0]
    return values


def manifest(root: Path, paths: list[Path]) -> tuple[str, list[dict[str, str]]]:
    rows = []
    for path in sorted(paths, key=lambda item: item.relative_to(root).as_posix()):
        rel = path.relative_to(root).as_posix()
        digest = sha(path.read_bytes())
        rows.append({"path": rel, "sha256": digest})
    payload = "".join(f"{row['path']} {row['sha256']}\n" for row in rows)
    return sha(payload.encode()), rows


def direct_member_accesses(source: str, start_line: int) -> list[dict[str, object]]:
    found: dict[tuple[str, str], dict[str, object]] = {}
    for match in re.finditer(r"\bdata\s*(?:\.|->)\s*([A-Za-z_]\w*)", source):
        kind = "call" if source[match.end():].lstrip().startswith("(") else "value_or_field"
        name = match.group(1)
        item = found.setdefault((name, kind), {"name": name, "kind": kind, "count": 0, "lines": []})
        item["count"] = int(item["count"]) + 1
        item["lines"].append(start_line + source.count("\n", 0, match.start()))
    return sorted(found.values(), key=lambda item: (str(item["name"]), str(item["kind"])))


def adapter_overrides(source: str) -> list[dict[str, object]]:
    clean = strip_comments(source)
    pattern = re.compile(
        r"(?P<signature>[^;{}]+?\b(?P<name>[A-Za-z_]\w*)\s*"
        r"\([^;{}]*\)\s*(?:const\s*)?(?:noexcept\s*)?)\s*"
        r"override\s*(?=;|\{)",
        re.S,
    )
    return [{
        "name": match.group("name"),
        "signature": " ".join(match.group("signature").split()),
        "line": line_of(clean, match.start()),
    } for match in pattern.finditer(clean)]


def class_body(source: str, class_name: str) -> tuple[str, int]:
    clean = strip_comments(source)
    match = re.search(rf"\bclass\s+{re.escape(class_name)}\b[^{{;]*{{", clean)
    if not match:
        raise SystemExit(f"class {class_name} is missing")
    opening = clean.find("{", match.start(), match.end())
    depth = 0
    for index in range(opening, len(clean)):
        if clean[index] == "{":
            depth += 1
        elif clean[index] == "}":
            depth -= 1
            if depth == 0:
                return clean[opening + 1:index], line_of(clean, opening + 1)
    raise SystemExit(f"class {class_name} has an unmatched body")


def nm_symbols(binary: Path, provider_members: set[str] | None = None) -> tuple[list[str], str]:
    output = subprocess.check_output(["nm", "-gU", str(binary)], text=True, errors="replace")
    symbols: set[str] = set()
    current_member: str | None = None
    for line in output.splitlines():
        heading = re.fullmatch(r"([^:\n]+):", line.strip())
        if heading:
            current_member = heading.group(1).rsplit("(", 1)[-1].removesuffix(")")
            continue
        fields = line.split()
        if len(fields) >= 3 and (provider_members is None or current_member in provider_members):
            symbol = fields[-1]
            if symbol not in {"(undefined)", "undefined"}:
                symbols.add(symbol)
    return sorted(symbols), output


def nm_undefined(binary: Path) -> tuple[list[str], str]:
    output = subprocess.check_output(["nm", "-u", str(binary)], text=True, errors="replace")
    names = sorted({line.split()[-1] for line in output.splitlines() if line.split()})
    return names, output


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--consumer-root", type=Path, required=True)
    parser.add_argument("--build-root", type=Path, required=True)
    parser.add_argument("--codec-source-root", type=Path, required=True)
    parser.add_argument("--install-prefix", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    repo = Path(__file__).resolve().parents[2]
    consumer = args.consumer_root.resolve()
    build = args.build_root.resolve()
    codec_source = args.codec_source_root.resolve()
    install = args.install_prefix.resolve()
    filter_header = consumer / "librecad/src/lib/filters/rs_filterdxfrw.h"
    filter_source = consumer / "librecad/src/lib/filters/rs_filterdxfrw.cpp"
    bundled_source = consumer / "libraries/libdxfrw/src"
    cache_path = build / "CMakeCache.txt"
    ninja_path = build / "build.ninja"
    prefix_headers = install / "include/libdxfrw"
    library = install / "lib/libdxfrw.3.0.0.dylib"
    bundled_archive = consumer.parent / "lc-bundled-build/liblibrecad_lib.a"
    target_config = install / "lib/cmake/libdxfrw/libdxfrwTargets-release.cmake"
    targets_file = install / "lib/cmake/libdxfrw/libdxfrwTargets.cmake"
    for path in (filter_header, filter_source, bundled_source / "drw_interface.h",
                 cache_path, ninja_path, prefix_headers, library, target_config, targets_file,
                 bundled_archive):
        if not path.exists():
            raise SystemExit(f"required inventory input is missing: {path}")

    prior_inputs = json.loads((repo / "docs/research/p0-c01-four-provider-input-inventory-2026-12-02.json").read_text())
    prior_consumer = json.loads((repo / "docs/research/p8-fresh-consumer-line-color-name-provider-2026-12-02.json").read_text())
    prior_provider = json.loads((repo / "docs/research/p8-consumer-closed-bulge-line-color-name-provider-2026-12-02.json").read_text())
    prior_dual_provider = json.loads((repo / "docs/research/p8-consumer-closed-bulge-dual-provider-2026-12-02.json").read_text())
    prior_filter = json.loads((repo / "docs/research/r61-filter-provider-inventory-2026-12-01.json").read_text())

    # Recompute the complete extracted LibreCAD archive content and mode digests.
    consumer_files = sorted(path for path in consumer.rglob("*") if path.is_file() and not path.is_symlink())
    symlinks = sorted(path.relative_to(consumer).as_posix() for path in consumer.rglob("*") if path.is_symlink())
    content_text = "".join(
        f"{path.relative_to(consumer).as_posix()} {sha(path.read_bytes())}\n"
        for path in consumer_files
    )
    mode_text = "".join(
        f"{path.relative_to(consumer).as_posix()} {'100755' if path.stat().st_mode & 0o111 else '100644'} {sha(path.read_bytes())}\n"
        for path in consumer_files
    )
    content_digest = sha(content_text.encode())
    mode_digest = sha(mode_text.encode())
    expected_consumer = prior_inputs["librecad"]
    if len(consumer_files) != expected_consumer["archiveFiles"] or symlinks:
        raise SystemExit("LibreCAD archive file count/symlink inventory differs from the selected input receipt")
    if content_digest != expected_consumer["contentManifestSha256"] or mode_digest != expected_consumer["gitModeAndContentManifestSha256"]:
        raise SystemExit("LibreCAD archive content or mode digest differs from the selected input receipt")

    # Recompute the exact candidate library source manifest.
    source_inputs = [path for group in ("src", "dwg2dxf", "cmake") for path in (codec_source / group).rglob("*") if path.is_file()]
    source_inputs.extend(codec_source / name for name in ("CMakeLists.txt", "libdxfrw_sources.cmake"))
    source_manifest_hash, source_manifest_rows = manifest(codec_source, source_inputs)
    expected_candidate = prior_provider["candidate"]
    if len(source_manifest_rows) != expected_candidate["manifestFileCount"] or source_manifest_hash != expected_candidate["manifestSha256"]:
        raise SystemExit("candidate codec source manifest differs from the pinned staged candidate")

    cache = parse_cache(cache_path)
    cache_values = cmake_values(cache_path, [
        "CMAKE_HOME_DIRECTORY", "CMAKE_BUILD_TYPE", "CMAKE_CXX_FLAGS_RELEASE",
        "CMAKE_PREFIX_PATH", "LIBRECAD_USE_SYSTEM_LIBDXFRW",
        "LIBRECAD_BUILD_SYSTEM_CODEC_TESTS", "BUILD_TESTS", "libdxfrw_DIR",
        "CMAKE_CXX_COMPILER", "CMAKE_GENERATOR",
    ])
    if Path(cache["CMAKE_HOME_DIRECTORY"]).resolve() != consumer:
        raise SystemExit("CMake cache is not configured from the pinned LibreCAD archive")
    if cache_values["LIBRECAD_USE_SYSTEM_LIBDXFRW"] != "ON":
        raise SystemExit("selected CMake cache does not enable the installed provider")
    if Path(cache_values["libdxfrw_DIR"]).resolve() != (install / "lib/cmake/libdxfrw"):
        raise SystemExit("CMake package resolution does not point at the selected install prefix")

    target_text = target_config.read_text()
    targets_text = targets_file.read_text()
    imported_match = re.search(r'IMPORTED_LOCATION_RELEASE\s+"([^"]+)"', target_text)
    if not imported_match:
        raise SystemExit("Release imported target location is absent")
    if imported_match.group(1) != "${_IMPORT_PREFIX}/lib/libdxfrw.3.0.0.dylib":
        raise SystemExit(f"unexpected imported Release location: {imported_match.group(1)}")
    interface_include_match = re.search(r'INTERFACE_INCLUDE_DIRECTORIES\s+"([^"]+)"', targets_text)
    interface_features_match = re.search(r'INTERFACE_COMPILE_FEATURES\s+"([^"]+)"', targets_text)

    ninja_filter_commands = subprocess.check_output(
        ["ninja", "-C", str(build), "-t", "commands", "librecad_system_codec_tests"], text=True
    ).splitlines()
    app_commands = subprocess.check_output(
        ["ninja", "-C", str(build), "-t", "commands", "librecad"], text=True
    ).splitlines()
    filter_commands = [
        command for command in ninja_filter_commands
        if " -c " in command and command.rstrip().endswith("/rs_filterdxfrw.cpp")
    ]
    if len(filter_commands) != 1:
        raise SystemExit(f"expected one selected system-profile filter compile command, found {len(filter_commands)}")
    filter_command = filter_commands[0]
    command_args = shlex.split(filter_command)
    compiler_version = subprocess.check_output([cache_values["CMAKE_CXX_COMPILER"], "--version"], text=True, stderr=subprocess.STDOUT).splitlines()[0]
    compile_standard = next((arg for arg in command_args if arg.startswith("-std=")), None)
    compile_definitions = sorted(arg[2:] for arg in command_args if arg.startswith("-D"))
    include_dirs = []
    for index, arg in enumerate(command_args):
        if arg in ("-I", "-isystem") and index + 1 < len(command_args):
            include_dirs.append(command_args[index + 1])
        elif arg.startswith("-I") and len(arg) > 2:
            include_dirs.append(arg[2:])
        elif arg.startswith("-isystem") and len(arg) > len("-isystem"):
            include_dirs.append(arg[len("-isystem"):])
    selected_include_dirs = [Path(path).resolve() for path in include_dirs if "/include/libdxfrw" in path]
    if prefix_headers.resolve() not in selected_include_dirs:
        raise SystemExit("filter compile command does not select the installed public header directory")
    if any("libraries/libdxfrw/src" in path for path in include_dirs):
        raise SystemExit("system-profile filter compile command unexpectedly includes the bundled provider")
    app_links = [command for command in app_commands if "libdxfrw.3.0.0.dylib" in command and "-o" in command]
    test_links = [command for command in ninja_filter_commands if "libdxfrw.3.0.0.dylib" in command and "-o" in command]
    if not app_links or not test_links:
        raise SystemExit("Ninja graph does not link both LibreCAD and its system-codec test target to the selected dylib")

    provider_headers = sorted(prefix_headers.rglob("*.h"))
    if len(provider_headers) != 17:
        raise SystemExit(f"expected 17 installed public and internal headers, found {len(provider_headers)}")
    header_rows = [{"path": path.relative_to(install / "include").as_posix(), "sha256": sha(path.read_bytes())} for path in provider_headers]
    header_manifest_text = "".join(f"{row['path']} {row['sha256']}\n" for row in header_rows)
    header_manifest_hash = sha(header_manifest_text.encode())
    expected_header = prior_provider["consumer"]["headerManifestSha256"]
    if header_manifest_hash != expected_header:
        raise SystemExit("installed header manifest differs from the exact consumer/provider receipts")

    public_headers = [path for path in provider_headers if path.parent == prefix_headers]
    filter_header_text = filter_header.read_text()
    filter_source_text = filter_source.read_text()
    clean_header = strip_comments(filter_header_text)
    clean_source = strip_comments(filter_source_text)
    interface_header = prefix_headers / "drw_interface.h"
    interface_text = interface_header.read_text()
    interface_body, interface_body_start_line = class_body(interface_text, "DRW_Interface")
    base_methods, callback_names = interface_methods(interface_body)
    all_overrides = adapter_overrides(filter_header_text)
    callback_overrides = [entry for entry in all_overrides if entry["name"] in callback_names]
    overridden = {str(item["name"]) for item in callback_overrides}
    pure_names = {name for name, item in base_methods.items() if item["pureVirtual"] and name in callback_names}
    pure_missing = sorted(pure_names - overridden)
    if pure_missing:
        raise SystemExit("adapter does not implement installed-provider pure callbacks: " + ", ".join(pure_missing))

    api_types = sorted(set(re.findall(r"\bDRW_[A-Za-z0-9_]+\b", clean_header + "\n" + clean_source)))
    owners: dict[str, list[dict[str, object]]] = defaultdict(list)
    cleaned_headers = {path: strip_comments(path.read_text()) for path in public_headers}
    for name in api_types:
        declaration = re.compile(rf"\b(?:class|struct|enum(?:\s+class)?|using|typedef)\b[^;{{}}]*\b{re.escape(name)}\b")
        for path, text in cleaned_headers.items():
            match = declaration.search(text)
            if match:
                owners[name].append({"header": path.relative_to(install / "include").as_posix(), "line": line_of(text, match.start())})
    symbolic_constants = sorted(name for name in api_types if name not in owners and name == name.upper())
    unmapped_types = sorted(set(api_types) - set(owners) - set(symbolic_constants))
    if unmapped_types:
        raise SystemExit("unmapped installed DRW type tokens: " + ", ".join(unmapped_types))

    method_matches = list(re.finditer(r"\bRS_FilterDXFRW::([A-Za-z_]\w*)\s*\(([^)]*)\)", clean_source))
    typed_callback_data = []
    typed_accesses: dict[tuple[str, str, str, str, tuple[str, ...]], dict[str, object]] = {}
    typed_var_pattern = re.compile(r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:[*&]\s*)?([A-Za-z_]\w*)\s*(?=;|=|\{|,|\)|\[)")
    for index, method in enumerate(method_matches):
        name = method.group(1)
        stop = method_matches[index + 1].start() if index + 1 < len(method_matches) else len(clean_source)
        body = clean_source[method.start():stop]
        param_type = re.search(r"\b(?:const\s+)?(DRW_[A-Za-z0-9_]+)\s*(?:\*|&)\s*data\b", method.group(2))
        callback = next((item for item in callback_overrides if item["name"] == name), None)
        if callback and param_type:
            typed_callback_data.append({
                "callback": name,
                "dataType": param_type.group(1),
                "sourceDefinitionLine": line_of(clean_source, method.start()),
                "memberExpressions": direct_member_accesses(body, line_of(clean_source, method.start())),
                "dataTypeOwnerHeaders": [owner["header"] for owner in owners.get(param_type.group(1), [])],
            })
        variable_types: dict[str, set[str]] = defaultdict(set)
        for match in typed_var_pattern.finditer(body):
            variable_types[match.group(2)].add(match.group(1))
        for access in re.finditer(r"\b([A-Za-z_]\w*)\s*(?:\.|->)\s*([A-Za-z_]\w*)", body):
            variable, member = access.group(1), access.group(2)
            types = variable_types.get(variable)
            if not types:
                continue
            kind = "call" if body[access.end():].lstrip().startswith("(") else "value_or_field"
            type_tuple = tuple(sorted(types))
            key = (name, variable, member, kind, type_tuple)
            row = typed_accesses.setdefault(key, {
                "method": name, "variable": variable, "typeCandidates": list(type_tuple),
                "member": member, "kind": kind, "count": 0, "lines": [],
                "ownerHeaderCandidates": sorted({owner["header"] for type_name in type_tuple for owner in owners[type_name]}),
            })
            row["count"] = int(row["count"]) + 1
            row["lines"].append(line_of(clean_source, method.start() + access.start()))

    bundled_headers = sorted(bundled_source.glob("*.h"))
    common_headers = []
    for installed_header in public_headers:
        bundled_header = bundled_source / installed_header.name
        if not bundled_header.exists():
            common_headers.append({"header": installed_header.name, "bundled": "absent", "installedSha256": sha(installed_header.read_bytes())})
        else:
            bundled_hash = sha(bundled_header.read_bytes())
            installed_hash = sha(installed_header.read_bytes())
            common_headers.append({
                "header": installed_header.name,
                "bundledSha256": bundled_hash,
                "installedSha256": installed_hash,
                "byteIdentical": bundled_hash == installed_hash,
            })
    bundled_body, _ = class_body((bundled_source / "drw_interface.h").read_text(), "DRW_Interface")
    bundled_methods, bundled_callback_names = interface_methods(bundled_body)
    installed_signature_deltas = []
    for name in sorted(callback_names | bundled_callback_names):
        installed = base_methods.get(name, {}).get("signature")
        bundled = bundled_methods.get(name, {}).get("signature")
        if installed != bundled:
            installed_signature_deltas.append({
                "callback": name,
                "bundledSignature": bundled,
                "installedSignature": installed,
                "bundledPureVirtual": bundled_methods.get(name, {}).get("pureVirtual"),
                "installedPureVirtual": base_methods.get(name, {}).get("pureVirtual"),
            })

    source_manifest = consumer / "libraries/libdxfrw/libdxfrw_sources.cmake"
    source_manifest_text = source_manifest.read_text()
    bundled_provider_members = {Path(name).name + ".o" for name in re.findall(r"src/([^\"\s]+\.cpp)", source_manifest_text)}
    if not bundled_provider_members:
        raise SystemExit("could not read bundled provider source object names")
    bundled_symbols, bundled_nm_output = nm_symbols(bundled_archive, bundled_provider_members)
    installed_symbols, installed_nm_output = nm_symbols(library)
    bundled_filter_object = consumer.parent / "lc-bundled-build/CMakeFiles/librecad_lib.dir/librecad/src/lib/filters/rs_filterdxfrw.cpp.o"
    system_filter_object = build / "CMakeFiles/librecad_lib.dir/librecad/src/lib/filters/rs_filterdxfrw.cpp.o"
    if not bundled_filter_object.is_file() or not system_filter_object.is_file():
        raise SystemExit("expected pinned bundled and system adapter objects are missing")
    if sha((consumer / "librecad/src/lib/filters/rs_filterdxfrw.cpp").read_bytes()) != prior_filter["files"]["librecad/src/lib/filters/rs_filterdxfrw.cpp"]["sha256"]:
        raise SystemExit("adapter source no longer matches the selected same-consumer input receipt")
    bundled_references, bundled_undefined_output = nm_undefined(bundled_filter_object)
    system_references, system_undefined_output = nm_undefined(system_filter_object)
    bundled_provider_references = sorted(set(bundled_references) & set(bundled_symbols))
    system_provider_references = sorted(set(system_references) & set(installed_symbols))
    shared_consumer_provider_references = sorted(set(bundled_provider_references) & set(system_provider_references))
    bundled_consumer_provider_only = sorted(set(bundled_provider_references) - set(system_provider_references))
    system_consumer_provider_only = sorted(set(system_provider_references) - set(bundled_provider_references))
    archive_member_headings = {
        line.strip()[:-1].rsplit("(", 1)[-1].removesuffix(")")
        for line in bundled_nm_output.splitlines()
        if re.fullmatch(r"[^:\n]+:", line.strip())
    }
    found_provider_members = sorted(bundled_provider_members & archive_member_headings)
    if len(found_provider_members) != len(bundled_provider_members):
        raise SystemExit("bundled archive does not contain every source listed by its provider manifest")
    bundled_symbol_set = set(bundled_symbols)
    installed_symbol_set = set(installed_symbols)
    symbols_shared = sorted(bundled_symbol_set & installed_symbol_set)
    symbols_bundle_only = sorted(bundled_symbol_set - installed_symbol_set)
    symbols_system_only = sorted(installed_symbol_set - bundled_symbol_set)
    signature_delta_kinds = {
        "newInstalledCallback": [],
        "removedFromInstalledCallback": [],
        "pureToDefault": [],
        "parameterOrReturnSignatureChange": [],
    }
    for delta in installed_signature_deltas:
        bundled_sig = delta["bundledSignature"]
        installed_sig = delta["installedSignature"]
        name = str(delta["callback"])
        if bundled_sig is None:
            signature_delta_kinds["newInstalledCallback"].append(name)
        elif installed_sig is None:
            signature_delta_kinds["removedFromInstalledCallback"].append(name)
        elif re.sub(r"\s*=\s*0\s*$", "", str(bundled_sig)) == re.sub(r"\s*=\s*0\s*$", "", str(installed_sig)) and delta["bundledPureVirtual"] != delta["installedPureVirtual"]:
            signature_delta_kinds["pureToDefault"].append(name)
        else:
            signature_delta_kinds["parameterOrReturnSignatureChange"].append(name)

    retained_layout_values = []
    for match in re.finditer(r"(?:std::[A-Za-z_][A-Za-z0-9_:<> ,]*|DRW::[A-Za-z_][A-Za-z0-9_:<>]*)\s+(m_[A-Za-z0-9_]+)\s*(?:=[^;]*)?;", clean_header):
        declaration = match.group(0).strip()
        if "DRW_" in declaration or "DRW::" in declaration:
            retained_layout_values.append({"declaration": declaration, "line": line_of(clean_header, match.start())})

    import_gate = re.search(r"bool canImport\b.*?\n\s*}", clean_header, re.S)
    export_gate = re.search(r"bool canExport\b.*?\n\s*}", clean_header, re.S)
    operation_names = ("canImport", "canExport", "fileImport", "fileExport", "writeHeader", "writeBlocks", "writeEntities")
    operation_lines = {}
    for name in operation_names:
        declaration = re.search(rf"\b{name}\s*\(", clean_header)
        definition = re.search(rf"RS_FilterDXFRW::{name}\s*\(", clean_source)
        operation_lines[name] = {
            "header": line_of(clean_header, declaration.start()) if declaration else None,
            "source": line_of(clean_source, definition.start()) if definition else None,
        }
    file_import_start = re.search(r"RS_FilterDXFRW::fileImport\s*\(", clean_source)
    file_export_start = re.search(r"RS_FilterDXFRW::fileExport\s*\(", clean_source)
    dwg_reader_construction = re.search(r"\bdwgR\s+dwgr\s*\(", clean_source)
    dwg_reader_read = re.search(r"dwgr\.read\(this,\s*true\)", clean_source)
    dxf_reader_construction = re.search(r"m_dxfR\s*=\s*new\s+dxfRW\s*\(", clean_source)
    dxf_reader_deletes = [line_of(clean_source, match.start()) for match in re.finditer(r"delete\s+m_dxfR\s*;", clean_source)]
    dwg_writer_scope = re.search(r"ExportWriterScope\s*<\s*dwgRW\s*>\s+activeWriter", clean_source)
    dxf_writer_scope = re.search(r"ExportWriterScope\s*<\s*dxfRW\s*>\s+activeWriter", clean_source)
    writer_helper = re.search(r"template\s*<\s*typename\s+Writer\s*>\s*class\s+ExportWriterScope\b.*?\n};", clean_source, re.S)
    scope_helper_lines = {}
    for helper_name, pattern in {
        "constructor": r"ExportWriterScope\s*\(",
        "destructor": r"~ExportWriterScope\s*\(",
        "reset": r"void\s+reset\s*\(",
    }.items():
        match = re.search(pattern, writer_helper.group(0)) if writer_helper else None
        scope_helper_lines[helper_name] = line_of(clean_source, writer_helper.start() + match.start()) if match and writer_helper else None
    payload_signature_kinds = {"constPointerOrReference": 0, "rvalueReference": 0, "other": 0}
    for callback in callback_overrides:
        signature = str(callback["signature"])
        if re.search(r"\bconst\s+DRW_[A-Za-z0-9_]+\s*(?:\*|&)", signature):
            payload_signature_kinds["constPointerOrReference"] += 1
        elif re.search(r"\bDRW_[A-Za-z0-9_]+\s*&&", signature):
            payload_signature_kinds["rvalueReference"] += 1
        else:
            payload_signature_kinds["other"] += 1

    library_hash = sha(library.read_bytes())
    expected_library_hash = prior_provider["candidate"]["librarySha256"]
    if library_hash != expected_library_hash:
        raise SystemExit("installed provider library hash differs from the staged candidate receipt")
    binary_info = subprocess.check_output(["file", str(library)], text=True).strip()
    if "arm64" not in binary_info:
        raise SystemExit("selected installed provider is not an arm64 Mach-O library")
    consumer_binary = Path(prior_consumer["consumer"]["binaryPath"])
    consumer_binary_hash = sha(consumer_binary.read_bytes())
    if consumer_binary_hash != prior_consumer["consumer"]["binarySha256"]:
        raise SystemExit("fresh LibreCAD system consumer binary no longer matches its receipt")

    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "date": "2026-12-02",
        "slice": "C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system",
        "status": "RESOLVED_INSTALLED_PROVIDER_SOURCE_CONFIGURATION_INVENTORY",
        "supportClaimEffect": "none",
        "scope": "Pins one LibreCAD system-provider build, installed libdxfrw artifact, selected headers, and source-level adapter contract. It is not a binary ABI or broad runtime qualification.",
        "consumer": {
            "repository": "LibreCAD/LibreCAD",
            "commit": expected_consumer["consumerCommit"],
            "tree": expected_consumer["consumerTree"],
            "sourceRoot": str(consumer),
            "archiveFileCount": len(consumer_files),
            "archiveContentManifestSha256": content_digest,
            "archiveModeContentManifestSha256": mode_digest,
            "archiveSymlinks": symlinks,
            "filterHeaderSha256": sha(filter_header.read_bytes()),
            "filterSourceSha256": sha(filter_source.read_bytes()),
            "freshSystemBinary": {"path": str(consumer_binary), "sha256": consumer_binary_hash, "providerHeadersFreshlyUsed": True},
        },
        "provider": {
            "selection": "CMake imported target libdxfrw::libdxfrw resolved from the selected install prefix; Ninja compile and link commands use the installed include directory and dylib.",
            "sourceBaseCommit": prior_provider["candidate"]["baseCommit"],
            "sourcePatchSha256": prior_provider["candidate"]["patchSha256"],
            "sourceManifestSha256": source_manifest_hash,
            "sourceManifestFileCount": len(source_manifest_rows),
            "installPrefix": str(install),
            "library": {"path": str(library), "sha256": library_hash, "file": binary_info},
            "importedTargetFile": {
                "path": str(target_config),
                "sha256": sha(target_config.read_bytes()),
                "importedLocation": imported_match.group(1),
                "targetsFile": str(targets_file),
                "targetsFileSha256": sha(targets_file.read_bytes()),
                "interfaceIncludeDirectories": interface_include_match.group(1) if interface_include_match else None,
                "interfaceCompileFeatures": interface_features_match.group(1) if interface_features_match else None,
            },
            "headers": header_rows,
            "headerManifestSha256": header_manifest_hash,
            "headerCount": len(provider_headers),
        },
        "buildConfiguration": {
            "buildRoot": str(build),
            "cacheSha256": sha(cache_path.read_bytes()),
            "ninjaGraphSha256": sha(ninja_path.read_bytes()),
            "selectedCacheEntries": cache_values,
            "compilerVersion": compiler_version,
            "filterCompileStandard": compile_standard,
            "filterCompileDefinitions": compile_definitions,
            "filterCompileCommandSha256": sha(filter_command.encode()),
            "filterCompileCommand": filter_command,
            "filterIncludeDirectories": include_dirs,
            "selectedSystemHeaderDirectory": str(prefix_headers),
            "appLinkCommandSha256": [sha(command.encode()) for command in app_links],
            "testLinkCommandSha256": [sha(command.encode()) for command in test_links],
            "appLinkCommands": app_links,
            "testLinkCommands": test_links,
            "configuredSystemOption": True,
            "bundledProviderCompileInFilterCommand": False,
        },
        "apiContract": {
            "directLibdxfrwIncludes": [
                {"header": match.group(1), "line": line_of(filter_header_text, match.start())}
                for match in re.finditer(r"^\s*#include\s+[\"<]([^\">]+)", filter_header_text, re.M)
                if match.group(1) in {"drw_interface.h", "libdxfrw.h", "libdwgr.h"}
            ],
            "installedInterfaceCallbackCount": len(callback_names),
            "installedPureCallbackCount": len(pure_names),
            "adapterOverrideCount": len(callback_overrides),
            "missingPureCallbacks": pure_missing,
            "inheritedCallbacks": sorted(callback_names - overridden),
            "interfaceCallbacks": [
                {"name": name, **entry, "line": int(entry["line"]) + interface_body_start_line - 1}
                for name, entry in sorted(base_methods.items())
                if name in callback_names
            ],
            "callbackOverrides": sorted(callback_overrides, key=lambda item: str(item["name"])),
            "publicTypeTokens": api_types,
            "publicTypeOwners": dict(sorted(owners.items())),
            "unmappedUppercaseDrwSymbolsClassifiedAsNonTypes": symbolic_constants,
            "unmappedTypeTokens": unmapped_types,
            "callbackDataMemberExpressions": typed_callback_data,
            "typedDrwObjectMemberExpressions": sorted(typed_accesses.values(), key=lambda row: (str(row["method"]), str(row["variable"]), str(row["member"]), str(row["kind"]))),
            "retainedDrwValueMembers": retained_layout_values,
            "sourceLevelLayoutScope": "Records by-value DRW members retained by the adapter and lexical field/method use. This does not measure C++ object layout, vtables, offsets, or ABI.",
        },
        "operationsAndOwnership": {
            "entryPointLines": operation_lines,
            "importFormatTokens": sorted(set(re.findall(r"RS2::(Format[A-Za-z0-9_]+)", import_gate.group(0))) - {"FormatType"}) if import_gate else [],
            "exportFormatTokens": sorted(set(re.findall(r"RS2::(Format[A-Za-z0-9_]+)", export_gate.group(0))) - {"FormatType"}) if export_gate else [],
            "callbackPayloadSignatureKinds": payload_signature_kinds,
            "dwgImportReader": {
                "constructLine": line_of(clean_source, dwg_reader_construction.start()) if dwg_reader_construction else None,
                "synchronousReadLine": line_of(clean_source, dwg_reader_read.start()) if dwg_reader_read else None,
                "ownership": "dwgR is a local object in fileImport and dispatches DRW_Interface callbacks during read(this, true); the source does not transfer reader ownership to the adapter.",
            },
            "dxfImportReader": {
                "constructLine": line_of(clean_source, dxf_reader_construction.start()) if dxf_reader_construction else None,
                "deleteLines": dxf_reader_deletes,
                "ownership": "m_dxfR is allocated and owned by RS_FilterDXFRW through readback and deferred dimension-style reference resolution, then deleted and cleared on success and failure paths.",
            },
            "exportWriters": {
                "dwgScopeLine": line_of(clean_source, dwg_writer_scope.start()) if dwg_writer_scope else None,
                "dxfScopeLine": line_of(clean_source, dxf_writer_scope.start()) if dxf_writer_scope else None,
                "scopeHelperLines": scope_helper_lines,
                "ownership": "ExportWriterScope owns each writer through unique_ptr and exposes a temporary raw observer pointer; reset clears the observer before destroying the writer.",
            },
            "sourceLevelOnly": True,
        },
        "bundledComparison": {
            "consumerBundledProviderTree": prior_dual_provider["source"]["bundledCodecTree"],
            "bundledSourcePath": str(bundled_source),
            "publicHeaderComparison": common_headers,
            "installedVsBundledInterfaceSignatureDeltaCount": len(installed_signature_deltas),
            "installedVsBundledInterfaceSignatureDeltas": installed_signature_deltas,
            "installedVsBundledInterfaceSignatureDeltaCategories": signature_delta_kinds,
            "exportedSymbols": {
                "selection": "Global defined symbols from the installed dylib compared with global defined symbols from only the bundled-provider object members listed by LibreCAD's libdxfrw_sources.cmake.",
                "bundledArchive": str(bundled_archive),
                "bundledArchiveSha256": sha(bundled_archive.read_bytes()),
                "bundledProviderObjectCount": len(found_provider_members),
                "bundledObjectNamesSha256": sha("\n".join(found_provider_members).encode()),
                "bundledUniqueSymbolCount": len(bundled_symbols),
                "bundledUniqueSymbolManifestSha256": sha("\n".join(bundled_symbols).encode()),
                "installedDylib": str(library),
                "installedUniqueSymbolCount": len(installed_symbols),
                "installedUniqueSymbolManifestSha256": sha("\n".join(installed_symbols).encode()),
                "sharedSymbolCount": len(symbols_shared),
                "bundledOnlySymbolCount": len(symbols_bundle_only),
                "installedOnlySymbolCount": len(symbols_system_only),
                "bundledOnlySamples": symbols_bundle_only[:100],
                "installedOnlySamples": symbols_system_only[:100],
                "sameFilterObjectProviderReferences": {
                    "bundledObject": str(bundled_filter_object),
                    "bundledObjectSha256": sha(bundled_filter_object.read_bytes()),
                    "systemObject": str(system_filter_object),
                    "systemObjectSha256": sha(system_filter_object.read_bytes()),
                    "bundledUndefinedProviderSymbolCount": len(bundled_provider_references),
                    "systemUndefinedProviderSymbolCount": len(system_provider_references),
                    "sharedConsumerProviderReferenceCount": len(shared_consumer_provider_references),
                    "bundledOnlyConsumerProviderReferenceCount": len(bundled_consumer_provider_only),
                    "systemOnlyConsumerProviderReferenceCount": len(system_consumer_provider_only),
                    "bundledOnlyConsumerProviderReferenceSamples": bundled_consumer_provider_only[:100],
                    "systemOnlyConsumerProviderReferenceSamples": system_consumer_provider_only[:100],
                    "undefinedOutputSha256": {
                        "bundledAdapterObject": sha(bundled_undefined_output.encode()),
                        "systemAdapterObject": sha(system_undefined_output.encode()),
                    },
                    "interpretation": "For the same LibreCAD adapter source, compare undefined references that resolve from the selected bundled-provider objects versus the installed provider's exported symbols. This is a selected link-surface check, not a complete ABI or runtime proof.",
                },
                "nmRawOutputSha256": {
                    "bundledProviderMembers": sha(bundled_nm_output.encode()),
                    "installedDylib": sha(installed_nm_output.encode()),
                },
                "limit": "Symbol-set differences are local artifact observations; equality does not establish binary ABI, and extra or missing symbols are not by themselves proof of consumer breakage.",
            },
            "scope": "Source/header comparison against the bundled provider pinned by the same 4544 consumer tree. It identifies API drift; it does not infer ABI compatibility or incompatibility from source text alone.",
        },
        "priorWorkflowEvidence": {
            "receipt": "docs/research/p8-fresh-consumer-line-color-name-provider-2026-12-02.json",
            "freshSystemBuild": prior_consumer["consumer"]["build"],
            "selectedRuntimeLogSha256": prior_consumer["closedBulge"]["systemLogSha256"],
            "runtimeScope": "Selected headless closed-polyline workflow only; not used as proof of API or ABI completeness.",
        },
        "limits": [
            "The pinned LibreCAD source archive is an extracted local snapshot with source/tree identity and full content/mode digests verified against the selected input receipt.",
            "The provider is a staged local candidate based on 901dff2f plus the pinned patch; it is not a released or committed package baseline.",
            "No binary symbols, class layouts, vtable slots, cross-platform ABI, native GUI, rendering, or full workflow compatibility is established.",
            "Ninja metadata is read without invoking a build; prior fresh-build status comes only from the linked workflow receipt.",
        ],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n")
    print(json.dumps({
        "output": str(args.output),
        "consumerFiles": len(consumer_files),
        "providerHeaders": len(provider_headers),
        "installedCallbacks": len(callback_names),
        "adapterOverrides": len(callback_overrides),
        "pureCallbacks": len(pure_names),
        "typeTokens": len(api_types),
        "typedDataCallbacks": len(typed_callback_data),
        "typedObjectMemberExpressions": sum(int(row["count"]) for row in typed_accesses.values()),
        "installedBundledSignatureDeltas": len(installed_signature_deltas),
        "librarySha256": library_hash,
    }, indent=2))


if __name__ == "__main__":
    main()
