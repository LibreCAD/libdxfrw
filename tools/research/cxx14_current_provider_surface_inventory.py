#!/usr/bin/env python3
"""Verify the pinned current installed-provider surface inventory for C0.2."""

import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path


SOURCE_REVISION = "0fb26e1a0d2bbe23b0d07f760418072246769982"
SOURCE_MANIFEST_SHA256 = "83d4e0d6c44484826848c51da80e341221f14935a139bbdbbc116fddf9937bef"
LIBRARY_SHA256 = "6a448231948917c4cc3f4a6f47625dc1ed6ab0f11e5bbe1b1a9c599eef0c8351"
BUILD_CACHE_SHA256 = "8acb78afc88e54cff7e48bc7cf4dd9f32d673182b2d9b2f2e2a4d77b2a1a9ea6"
BUILD_NINJA_SHA256 = "58214359b29cab301f7661c908c5812baf501110885a9d0677ff6c3f3e87d15c"
HEADER_NAMES = (
    "drw_acis.h", "drw_base.h", "drw_classes.h", "drw_datastorage.h",
    "drw_dwg_physical_source.h", "drw_dxf_capabilities.h",
    "drw_dxf_extrusion.h", "drw_entities.h", "drw_header.h",
    "drw_interface.h", "drw_objects.h", "libdwgr.h", "libdxfrw.h",
)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def run(*args):
    return subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          check=True).stdout


def read_git_blob(repo, revision, relpath):
    return run("git", "-C", str(repo), "show", revision + ":" + relpath)


def parse_cache(cache):
    out = {}
    for line in cache.read_text().splitlines():
        if ":" not in line or "=" not in line or line.startswith("//"):
            continue
        key, value = line.split("=", 1)
        out[key.split(":", 1)[0]] = value
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo-root", type=Path, required=True,
                        help="Git repository containing SOURCE_REVISION")
    parser.add_argument("--build-root", type=Path, required=True)
    parser.add_argument("--install-root", type=Path, required=True)
    parser.add_argument("--source-manifest", type=Path, required=True,
                        help="270-file manifest used for the verified build")
    parser.add_argument("--export-list", type=Path, required=True)
    parser.add_argument("--receipt", type=Path, required=True)
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    build = args.build_root.resolve()
    install = args.install_root.resolve()
    manifest_path = args.source_manifest.resolve()
    lib = install / "lib/libdxfrw.3.0.0.dylib"
    cache_path = build / "CMakeCache.txt"
    ninja_path = build / "build.ninja"

    manifest_bytes = manifest_path.read_bytes()
    if digest(manifest_bytes) != SOURCE_MANIFEST_SHA256:
        raise SystemExit("source manifest digest does not match the frozen C0.2 input")
    manifest = []
    for line in manifest_bytes.decode("utf-8").splitlines():
        path, expected = line.rsplit(" ", 1)
        actual = digest(read_git_blob(repo, SOURCE_REVISION, path))
        if actual != expected:
            raise SystemExit("source manifest differs from pinned revision at " + path)
        manifest.append(path)
    if len(manifest) != 270:
        raise SystemExit("expected 270 source/build inputs, got " + str(len(manifest)))

    if digest(lib.read_bytes()) != LIBRARY_SHA256:
        raise SystemExit("installed provider binary differs from the frozen build")
    if digest(cache_path.read_bytes()) != BUILD_CACHE_SHA256:
        raise SystemExit("CMake cache differs from the frozen build")
    if digest(ninja_path.read_bytes()) != BUILD_NINJA_SHA256:
        raise SystemExit("Ninja build graph differs from the frozen build")

    installed_headers = {}
    for name in HEADER_NAMES:
        header = install / "include/libdxfrw" / name
        source_blob = read_git_blob(repo, SOURCE_REVISION, "src/" + name)
        header_bytes = header.read_bytes()
        if header_bytes != source_blob:
            raise SystemExit("installed header differs from pinned source: " + name)
        installed_headers[name] = digest(header_bytes)
    actual_names = sorted(p.name for p in (install / "include/libdxfrw").glob("*.h"))
    if actual_names != sorted(HEADER_NAMES):
        raise SystemExit("installed public header set changed")

    raw_symbols = run("/usr/bin/nm", "-gU", str(lib))
    sorted_symbols = b"\n".join(sorted(raw_symbols.splitlines())) + b"\n"
    args.export_list.parent.mkdir(parents=True, exist_ok=True)
    args.export_list.write_bytes(sorted_symbols)
    symbol_count = len(sorted_symbols.splitlines())

    cache = parse_cache(cache_path)
    cmake_version = run("cmake", "--version").decode().splitlines()[0]
    compiler_version = run(cache["CMAKE_CXX_COMPILER"], "--version").decode().splitlines()[:2]
    ninja_version = run("ninja", "--version").decode().strip()
    compile_line = next(
        line for line in (build / "build.ninja").read_text().splitlines()
        if line.startswith("  FLAGS = ") and "-std=c++17" in line
    )
    install_name = run("/usr/bin/otool", "-D", str(lib)).decode().splitlines()[1]
    dependencies = run("/usr/bin/otool", "-L", str(lib)).decode().splitlines()[1:]
    arch = run("/usr/bin/lipo", "-info", str(lib)).decode().strip()
    file_type = run("/usr/bin/file", str(lib)).decode().strip()

    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "date": "2026-12-02",
        "slice": "C0.2.remaining-after-dwg-value-callback.s01.current-provider-surface",
        "status": "PASS_CURRENT_CANDIDATE_INVENTORY_ONLY",
        "source": {
            "revision": SOURCE_REVISION,
            "manifestPath": str(manifest_path),
            "manifestEntries": len(manifest),
            "manifestSha256": digest(manifest_bytes),
            "manifestBinding": "Every manifest path was re-read from the pinned Git revision and its blob SHA-256 matched.",
            "installedPublicHeaders": installed_headers,
        },
        "build": {
            "cmakeVersion": cmake_version,
            "ninjaVersion": ninja_version,
            "compiler": cache["CMAKE_CXX_COMPILER"],
            "compilerVersion": compiler_version,
            "generator": cache["CMAKE_GENERATOR"],
            "buildType": cache["CMAKE_BUILD_TYPE"],
            "cxxStandard": "C++17",
            "compileFlags": compile_line.strip().removeprefix("FLAGS = "),
            "sharedLibrary": cache["BUILD_SHARED_LIBS"],
            "tests": cache["LIBDXFRW_BUILD_TESTS"],
            "docs": cache["LIBDXFRW_BUILD_DOC"],
            "dwg2dxf": cache["LIBDXFRW_BUILD_DWG2DXF"],
            "cacheSha256": digest(cache_path.read_bytes()),
            "ninjaGraphSha256": digest(ninja_path.read_bytes()),
        },
        "provider": {
            "artifact": str(lib),
            "sha256": digest(lib.read_bytes()),
            "architecture": arch,
            "fileType": file_type,
            "installName": install_name,
            "dependencies": dependencies,
            "version": "3.0.0; compatibility version 3.0.0; current version 3.0.0",
        },
        "exports": {
            "command": "/usr/bin/nm -gU <installed-library>, sorted under bytewise C locale",
            "count": symbol_count,
            "sortedList": str(args.export_list),
            "sortedListSha256": digest(sorted_symbols),
            "rawNmSha256": digest(raw_symbols),
        },
        "limits": [
            "This is one local AppleClang arm64 Release shared-library candidate, not an identified supported or shipped release.",
            "The inventory does not establish old-binary compatibility, complete type layout, vtable compatibility, or C++14 support.",
            "Consumer source/build contracts and the supported-release ABI decision remain separate open slices.",
        ],
    }
    args.receipt.parent.mkdir(parents=True, exist_ok=True)
    args.receipt.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({
        "sourceRevision": SOURCE_REVISION,
        "headerCount": len(installed_headers),
        "providerSha256": receipt["provider"]["sha256"],
        "exportCount": symbol_count,
        "exportListSha256": receipt["exports"]["sortedListSha256"],
        "receipt": str(args.receipt),
        "exports": str(args.export_list),
    }, indent=2))


if __name__ == "__main__":
    main()
