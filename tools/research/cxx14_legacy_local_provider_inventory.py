#!/usr/bin/env python3
"""Verify the observed older local provider inventory for C0.2."""

import argparse
import gzip
import hashlib
import json
import subprocess
from pathlib import Path


OLD_HEADER_REVISION = "d2fd96b9ebe07660a9bfbbd33124eb34aad07ca2"
OLD_ARCHIVE_SHA256 = "80d2cd9d292cd05321987c3da15fc512a094b62187a425cc94718b8513ca99e4"
OLD_PC_SHA256 = "156c188f9434f4eddf73b20b64cb10d9c680b49b9b29cae579bebd8b8af08002"
OLD_NM_SHA256 = "765b568947cab51cb4dee3e4692d58bd0384bcafd02beea9ea398db4e9a59cb2"
CURRENT_REVISION = "0fb26e1a0d2bbe23b0d07f760418072246769982"
CURRENT_LIBRARY_SHA256 = "6a448231948917c4cc3f4a6f47625dc1ed6ab0f11e5bbe1b1a9c599eef0c8351"
RUN_LOG_SHA256 = "41fe2015b60fe84f388536d97ad08e3b757be073ef51ef06f03e2a299b3fd7d4"
OLD_OUTPUTS = {
    "old.dxf": "89743ef36d4b3b05d4227a740950a0cceed73acf4b0d3295f9c571f7c367b944",
    "current.dxf": "201c02beda128d39c6005f4a720ce6bc08f0940342fee47cdb563952d56b3da4",
    "facade.dxf": "201c02beda128d39c6005f4a720ce6bc08f0940342fee47cdb563952d56b3da4",
}
HEADER_NAMES = (
    "drw_base.h", "drw_classes.h", "drw_entities.h", "drw_header.h",
    "drw_interface.h", "drw_objects.h", "libdwgr.h", "libdxfrw.h",
)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def run(*args):
    return subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          check=True).stdout


def git_blob(repo, revision, path):
    return run("git", "-C", str(repo), "show", revision + ":" + path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo-root", type=Path, required=True)
    parser.add_argument("--old-prefix", type=Path, required=True)
    parser.add_argument("--current-install", type=Path, required=True)
    parser.add_argument("--run-dir", type=Path, required=True)
    parser.add_argument("--run-log", type=Path, required=True)
    parser.add_argument("--symbol-list", type=Path, required=True)
    parser.add_argument("--receipt", type=Path, required=True)
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    old = args.old_prefix.resolve()
    current = args.current_install.resolve()
    run_dir = args.run_dir.resolve()
    run_log = args.run_log.resolve()
    archive = old / "lib/libdxfrw.a"
    pc = old / "lib/pkgconfig/libdxfrw.pc"
    current_lib = current / "lib/libdxfrw.3.0.0.dylib"

    if digest(archive.read_bytes()) != OLD_ARCHIVE_SHA256:
        raise SystemExit("the observed older archive has changed")
    if digest(pc.read_bytes()) != OLD_PC_SHA256:
        raise SystemExit("the observed pkg-config file has changed")
    if digest(current_lib.read_bytes()) != CURRENT_LIBRARY_SHA256:
        raise SystemExit("the selected current provider has changed")
    if digest(run_log.read_bytes()) != RUN_LOG_SHA256:
        raise SystemExit("the recorded adapter run log has changed")

    headers = {}
    for name in HEADER_NAMES:
        installed = (old / "include/libdxfrw" / name).read_bytes()
        expected = git_blob(repo, OLD_HEADER_REVISION, "src/" + name)
        if installed != expected:
            raise SystemExit("older installed header differs from its pinned source: " + name)
        headers[name] = digest(installed)
    actual_header_names = sorted(p.name for p in (old / "include/libdxfrw").glob("*.h"))
    if actual_header_names != sorted(HEADER_NAMES):
        raise SystemExit("older installed public header set changed")

    tag = "1.0.1"
    tag_matches = []
    for name in HEADER_NAMES:
        if git_blob(repo, tag, "src/" + name) == (old / "include/libdxfrw" / name).read_bytes():
            tag_matches.append(name)
    if tag_matches:
        raise SystemExit("unexpectedly, an installed header now matches the 1.0.1 tag")

    raw_nm = run("/usr/bin/nm", "-gU", str(archive))
    sorted_nm = b"\n".join(sorted(raw_nm.splitlines())) + b"\n"
    if digest(sorted_nm) != OLD_NM_SHA256:
        raise SystemExit("older archive symbol inventory differs from the frozen output")
    symbol_lines = sorted_nm.splitlines()
    nonempty = [line for line in symbol_lines if line.strip()]
    member_headings = [line for line in nonempty if line.endswith(b":")]
    symbol_records = [line for line in nonempty if not line.endswith(b":")]
    compressed_nm = gzip.compress(sorted_nm, mtime=0)
    args.symbol_list.parent.mkdir(parents=True, exist_ok=True)
    args.symbol_list.write_bytes(compressed_nm)
    if gzip.decompress(args.symbol_list.read_bytes()) != sorted_nm:
        raise SystemExit("compressed archive symbol inventory failed its round-trip check")

    pkg_version = run("pkg-config", "--modversion", "libdxfrw").decode().strip()
    pkg_prefix = run("pkg-config", "--variable=prefix", "libdxfrw").decode().strip()
    pkg_libdir = run("pkg-config", "--variable=libdir", "libdxfrw").decode().strip()
    pkg_flags = run("pkg-config", "--cflags", "--libs", "libdxfrw").decode().strip()
    if (pkg_version, pkg_prefix, pkg_libdir) != ("1.0.1", "/usr/local", "|/usr/local/lib"):
        raise SystemExit("pkg-config no longer selects the recorded /usr/local provider")

    output_hashes = {}
    for name, expected in OLD_OUTPUTS.items():
        path = run_dir / name
        actual = digest(path.read_bytes())
        if actual != expected:
            raise SystemExit("adapter output changed: " + name)
        output_hashes[name] = actual
    log = run_log.read_text(errors="replace")
    required = (
        "PASS: linked provider wrote and read one AC1015 LINE",
        "PASS: selected local producer, source-compatibility and sidecar experiment",
        "PASS: /private/tmp/libdxfrw-cxx14-old-provider-current-20261202/old.dxf AC1015 exact endpoints",
    )
    if any(token not in log for token in required):
        raise SystemExit("adapter run log is missing the expected old-provider/peer result")
    peer_python = Path("/private/tmp/libdxfrw-ezdxf-venv-20261128/bin/python")
    ezdxf_version = run(str(peer_python), "-c", "import ezdxf; print(ezdxf.__version__)").decode().strip()
    if ezdxf_version != "1.4.5":
        raise SystemExit("the peer reader version differs from the recorded experiment")

    run_files = {}
    for path in sorted(run_dir.iterdir()):
        if path.is_file():
            run_files[path.name] = {"sha256": digest(path.read_bytes()), "bytes": path.stat().st_size}

    receipt = {
        "schema": "libdxfrw-research-receipt-v1",
        "date": "2026-12-02",
        "slice": "C0.2.remaining-after-dwg-value-callback.s01.legacy-local-provider",
        "status": "PASS_LOCAL_PROVIDER_INVENTORY_ONLY",
        "legacyLocalProvider": {
            "prefix": str(old),
            "pkgConfigFile": str(pc),
            "pkgConfigFileSha256": digest(pc.read_bytes()),
            "pkgConfigVersion": pkg_version,
            "pkgConfigPrefix": pkg_prefix,
            "pkgConfigLibdir": pkg_libdir,
            "pkgConfigFlags": pkg_flags,
            "pkgConfigNote": "The installed libdir begins with a literal pipe; the focused adapter used the explicit absolute static archive.",
            "archive": str(archive),
            "archiveSha256": digest(archive.read_bytes()),
            "archiveArchitecture": run("/usr/bin/lipo", "-info", str(archive)).decode().strip(),
            "installedPublicHeaders": headers,
            "headerSourceRevision": OLD_HEADER_REVISION,
            "headerMatchesReleaseTag": tag_matches,
            "exportInventory": {
                "command": "/usr/bin/nm -gU <archive>; bytewise sort of complete output",
                "recordLineCountIncludingMemberHeadingsAndSeparators": len(symbol_lines),
                "memberHeadingCount": len(member_headings),
                "definedGlobalSymbolRecordCount": len(symbol_records),
                "sortedNmSha256": digest(sorted_nm),
                "compressedSortedNm": str(args.symbol_list),
                "compressedSha256": digest(compressed_nm),
                "compressedBytes": len(compressed_nm),
                "compression": "gzip with mtime=0; decompress to recover complete sorted nm text",
            },
        },
        "currentProviderComparison": {
            "sourceRevision": CURRENT_REVISION,
            "library": str(current_lib),
            "librarySha256": digest(current_lib.read_bytes()),
            "note": "Current provider is the separately inventoried AppleClang arm64 C++17 shared candidate; no binary ABI claim is inferred.",
        },
        "adapterExperiment": {
            "command": "bash tools/research/cxx14_abi_probe/run_macos.sh /usr/local /private/tmp/text-shadow-current-provider/install /private/tmp/libdxfrw-cxx14-old-provider-current-20261202 /private/tmp/libdxfrw-ezdxf-venv-20261128/bin/python",
            "script": "tools/research/cxx14_abi_probe/run_macos.sh",
            "scriptSha256": digest((repo / "tools/research/cxx14_abi_probe/run_macos.sh").read_bytes()),
            "legacyAdapterSourceSha256": digest((repo / "tools/research/cxx14_abi_probe/legacy_adapter.cpp").read_bytes()),
            "peerScriptSha256": digest((repo / "tools/research/cxx14_abi_probe/peer_readback.py").read_bytes()),
            "compilerVersion": run("/usr/bin/clang++", "--version").decode().splitlines()[:2],
            "peerReader": "ezdxf " + ezdxf_version,
            "runLog": str(run_log),
            "runLogSha256": digest(run_log.read_bytes()),
            "result": "Strict C++14 x86_64 adapter linked the local static archive under Rosetta and wrote/reopened one AC1015 LINE. Same source against current headers failed strict C++14 and passed C++17 with the arm64 shared library. A separate C++14 client used a C ABI sidecar; ezdxf 1.4.5 reopened all three outputs with exact endpoints and no audit errors/fixes.",
            "headerSizeComparison": {
                "old": (run_dir / "old-header-sizes.txt").read_text().strip(),
                "current": (run_dir / "current-header-sizes.txt").read_text().strip(),
                "scope": "AppleClang 21 arm64 C++17 same-target source-header size observation; not a link or ABI guarantee for the x86_64 archive.",
            },
            "selectedOutputSha256": output_hashes,
            "runArtifacts": run_files,
        },
        "provenanceDisposition": {
            "observedFacts": "One local /usr/local static archive, pkg-config 1.0.1 metadata and eight installed headers were measured; all headers match the pinned Git source revision above.",
            "unknown": [
                "Archive source commit and build recipe",
                "Release channel and support status",
                "Whether this ABI-3 artifact was shipped",
            ],
            "rule": "Matching headers and pkg-config metadata do not prove binary provenance or a supported shipped release.",
        },
        "limits": [
            "This is one local macOS installation and one generated AC1015 LINE; the old static x86_64 archive and current arm64 dylib differ in architecture.",
            "No prebuilt old C++ adapter was loaded against the current dylib; the C ABI sidecar is not a replacement DRW_Interface or full C++14 library.",
            "No released ABI-3 artifact, complete old/new callback model, Windows/Linux ABI, or whole-library C++14 build is qualified.",
            "C0.2 release provenance, consumer closure and compatible ABI strategy remain open.",
        ],
    }
    args.receipt.parent.mkdir(parents=True, exist_ok=True)
    args.receipt.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({
        "slice": receipt["slice"],
        "headerCount": len(headers),
        "archiveSha256": receipt["legacyLocalProvider"]["archiveSha256"],
        "symbolRecords": len(symbol_records),
        "nmSha256": digest(sorted_nm),
        "compressedBytes": len(compressed_nm),
        "adapterLogSha256": receipt["adapterExperiment"]["runLogSha256"],
        "receipt": str(args.receipt),
        "symbols": str(args.symbol_list),
    }, indent=2))


if __name__ == "__main__":
    main()
