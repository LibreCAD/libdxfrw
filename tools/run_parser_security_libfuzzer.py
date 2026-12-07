#!/usr/bin/env python3
"""Run bounded hosted libFuzzer smokes and seal their corpus evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time


SENTINEL = b"AutoCAD Binary DXF\r\n\x1a\x00"
FUZZERS = (
    ("dxf_ascii", "libdxfrw_fuzz_dxf_ascii", 1 << 20),
    ("dxf_binary", "libdxfrw_fuzz_dxf_binary", (1 << 20) - len(SENTINEL)),
    ("dwg", "libdxfrw_fuzz_dwg", 1 << 20),
)
SOURCE_FILES = (
    ".github/workflows/parser-security.yml",
    "CMakeLists.txt",
    "tests/fuzz/fuzz_dxf_ascii.cpp",
    "tests/fuzz/fuzz_dxf_binary.cpp",
    "tests/fuzz/fuzz_dwg.cpp",
    "tests/fuzz/fuzz_null_interface.h",
    "tests/fuzz/generate_binary_seed.cpp",
    "tests/fixtures/README.md",
    "tests/fixtures/dxf/ac1015_ellipse_freecad_control.dxf",
    "tests/fixtures/dwg/ordinary_enc_AC1021.dwg",
)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def hash_tree(root: Path) -> dict[str, str]:
    return {
        str(path.relative_to(root)): sha256(path)
        for path in sorted(root.rglob("*")) if path.is_file()
    }


def command_text(command: list[str]) -> str:
    result = subprocess.run(command, check=False, text=True,
                            stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    return result.stdout.strip()


def fuzzer_stats(log_path: Path) -> dict[str, int]:
    fields = {
        "executedInputs": "number_of_executed_units",
        "peakRssMiB": "peak_rss_mb",
    }
    result: dict[str, int] = {}
    for line in log_path.read_text(encoding="utf-8", errors="replace").splitlines():
        match = re.match(r"\s*stat::([a-z_]+):\s*(\d+)\s*$", line)
        if match:
            for key, field in fields.items():
                if match.group(1) == field:
                    result[key] = int(match.group(2))
    return result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    root = args.root.resolve()
    build_dir = args.build_dir.resolve()
    output_dir = args.output_dir.resolve()
    manifest_path = output_dir / "run-manifest.json"

    corpora = {
        "dxf_ascii": output_dir / "corpus" / "dxf_ascii",
        "dxf_binary": output_dir / "corpus" / "dxf_binary",
        "dwg": output_dir / "corpus" / "dwg",
    }
    artifacts = {
        name: output_dir / "artifacts" / name for name, _, _ in FUZZERS
    }
    logs = {name: output_dir / "logs" / (name + ".log")
            for name, _, _ in FUZZERS}
    output_dir.mkdir(parents=True, exist_ok=True)

    def git_text(*git_args: str) -> str:
        result = subprocess.run(["git", *git_args], cwd=root, check=True,
                                text=True, stdout=subprocess.PIPE)
        return result.stdout.strip()

    source_hashes = {
        name: sha256(root / name) for name in SOURCE_FILES
    }
    clang = command_text(["clang++-18", "--version"])
    manifest: dict[str, object] = {
        "schema": "libdxfrw-parser-security-libfuzzer-run-v1",
        "status": "preparing",
        "github": {
            "runId": os.environ.get("GITHUB_RUN_ID"),
            "runAttempt": os.environ.get("GITHUB_RUN_ATTEMPT"),
            "event": os.environ.get("GITHUB_EVENT_NAME"),
            "ref": os.environ.get("GITHUB_REF"),
            "commit": git_text("rev-parse", "HEAD"),
            "tree": git_text("rev-parse", "HEAD^{tree}"),
        },
        "runner": {
            "label": "ubuntu-24.04",
            "os": os.environ.get("RUNNER_OS"),
            "arch": os.environ.get("RUNNER_ARCH"),
            "imageOS": os.environ.get("ImageOS"),
            "imageVersion": os.environ.get("ImageVersion"),
        },
        "toolchain": {
            "clang": clang,
            "source": "https://github.com/actions/runner-images/blob/main/images/ubuntu/Ubuntu2404-Readme.md",
            "cmake": command_text(["cmake", "--version"]).splitlines()[0],
            "ninja": command_text(["ninja", "--version"]),
            "llvmSymbolizer": shutil.which("llvm-symbolizer-18")
            or shutil.which("llvm-symbolizer"),
            "libFuzzer": "Clang 18 libFuzzer runtime, linked by CMake targets",
        },
        "sourceSha256": source_hashes,
        "build": {
            "generator": "Ninja",
            "buildType": "RelWithDebInfo",
            "cmakeOptions": {
                "CMAKE_C_COMPILER": "clang-18",
                "CMAKE_CXX_COMPILER": "clang++-18",
                "LIBDXFRW_BUILD_LIBFUZZER": "ON",
                "LIBDXFRW_BUILD_TESTS": "OFF",
            },
            "instrumentation": [
                "-fsanitize=fuzzer-no-link,address,undefined",
                "-fno-omit-frame-pointer",
                "-fno-sanitize-recover=undefined",
            ],
            "targets": [target for _, target, _ in FUZZERS]
            + ["libdxfrw_fuzz_seed_generator"],
        },
        "limits": {
            "maxTotalSecondsPerFuzzer": 5,
            "inputTimeoutSeconds": 3,
            "rssLimitMiB": 2048,
            "maxInputBytes": {name: max_len for name, _, max_len in FUZZERS},
            "jobTimeoutMinutes": 25,
            "artifactRetentionDays": 90,
        },
        "seedProvenance": {
            "ascii": "locally authored tracked fixture; tests/fixtures/README.md",
            "binary": "generated by the in-tree AC1024 binary DXF seed generator; 22-byte sentinel removed for the fuzzer, which prepends it",
            "dwg": "tracked LibreCAD project-authored fixture; tests/fixtures/README.md",
        },
    }

    def seal() -> None:
        manifest_path.write_text(
            json.dumps(manifest, indent=2, sort_keys=True) + "\n",
            encoding="utf-8")

    seal()
    failure = False
    try:
        for directory in [*corpora.values(), *artifacts.values(),
                          output_dir / "logs"]:
            directory.mkdir(parents=True, exist_ok=True)

        shutil.copyfile(
            root / "tests/fixtures/dxf/ac1015_ellipse_freecad_control.dxf",
            corpora["dxf_ascii"] / "initial.dxf")
        shutil.copyfile(
            root / "tests/fixtures/dwg/ordinary_enc_AC1021.dwg",
            corpora["dwg"] / "initial.dwg")

        generated_full = output_dir / "generated-binary-full.dxf"
        seed_generator = build_dir / "libdxfrw_fuzz_seed_generator"
        with (output_dir / "seed-generation.log").open("w", encoding="utf-8") as log:
            result = subprocess.run([str(seed_generator), str(generated_full)],
                                    cwd=root, check=False, text=True,
                                    stdout=log, stderr=subprocess.STDOUT)
        if result.returncode != 0:
            raise RuntimeError("binary DXF seed generator exited %d" % result.returncode)
        generated_bytes = generated_full.read_bytes()
        if not generated_bytes.startswith(SENTINEL):
            raise RuntimeError("generated binary DXF seed lacks its expected sentinel")
        binary_payload = corpora["dxf_binary"] / "initial.bin"
        binary_payload.write_bytes(generated_bytes[len(SENTINEL):])
        manifest["seedSha256"] = {
            "dxf_ascii/initial.dxf": sha256(corpora["dxf_ascii"] / "initial.dxf"),
            "dxf_binary/initial.bin": sha256(binary_payload),
            "dxf_binary/generated-full.dxf": sha256(generated_full),
            "dwg/initial.dwg": sha256(corpora["dwg"] / "initial.dwg"),
        }
        manifest["initialCorpusSha256"] = {
            name: hash_tree(path) for name, path in corpora.items()
        }
        seal()

        symbolizer = manifest["toolchain"]["llvmSymbolizer"]  # type: ignore[index]
        base_env = os.environ.copy()
        if symbolizer:
            base_env["LLVM_SYMBOLIZER_PATH"] = str(symbolizer)
        manifest["buildEvidenceSha256"] = {
            name: sha256(build_dir / name)
            for name in ("CMakeCache.txt", "compile_commands.json")
            if (build_dir / name).is_file()
        }
        resource_dir = command_text(["clang++-18", "-print-resource-dir"])
        runtime_files = sorted(Path(resource_dir).rglob("libclang_rt.fuzzer*.a"))
        manifest["libFuzzerRuntimeSha256"] = {
            str(path): sha256(path) for path in runtime_files
        }
        seal()
        run_results: dict[str, dict[str, object]] = {}
        for name, target, max_len in FUZZERS:
            command = [
                str(build_dir / target),
                "-max_total_time=5",
                "-timeout=3",
                "-rss_limit_mb=2048",
                "-max_len=%d" % max_len,
                "-seed=20261205",
                "-print_final_stats=1",
                "-artifact_prefix=%s/" % artifacts[name],
                str(corpora[name]),
            ]
            start = time.monotonic()
            exit_code = 124
            try:
                with logs[name].open("w", encoding="utf-8") as log:
                    result = subprocess.run(command, cwd=root, check=False,
                                            stdout=log, stderr=subprocess.STDOUT,
                                            env=base_env, timeout=20)
                exit_code = result.returncode
            except subprocess.TimeoutExpired:
                with logs[name].open("a", encoding="utf-8") as log:
                    log.write("\nRunner wrapper timed out after 20 seconds.\n")
            elapsed = time.monotonic() - start
            run_results[name] = {
                "command": command,
                "exitCode": exit_code,
                "elapsedSeconds": round(elapsed, 3),
                **fuzzer_stats(logs[name]),
                "log": str(logs[name].relative_to(output_dir)),
            }
            if exit_code != 0:
                failure = True
            manifest["fuzzRuns"] = run_results
            seal()

        manifest["finalCorpusSha256"] = {
            name: hash_tree(path) for name, path in corpora.items()
        }
        manifest["crashArtifactSha256"] = {
            name: hash_tree(path) for name, path in artifacts.items()
        }
        manifest["status"] = "failed" if failure else "completed"
    except Exception as exc:  # Preserve manifest and logs for setup failures too.
        failure = True
        manifest["status"] = "failed"
        manifest["setupError"] = "%s: %s" % (type(exc).__name__, exc)
    seal()
    return 1 if failure else 0


if __name__ == "__main__":
    sys.exit(main())
