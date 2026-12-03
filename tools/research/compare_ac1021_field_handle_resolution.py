#!/usr/bin/env python3
"""Compare FIELD handle-resolution peer logs with one source-bound ODA DXF.

This is a graph comparison, not proof of a DWG wire layout or native semantics.
The source and derivative drawings remain external to the repository.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
SOURCE_SHA = "7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1"
ODA_SHA = "69ac93f16d7895e44e48448a25de60378be8af8d1fc7a36764da8feb33cbe989"
PATTERN = re.compile(r"FIELD ([0-9A-F]+) TYPE (\w+) TARGET (\w+) OBJECTS (.*)")

spec = importlib.util.spec_from_file_location(
    "field_spans", ROOT / "tools/research/verify_ac1021_metric_field_spans.py")
spans = importlib.util.module_from_spec(spec)
spec.loader.exec_module(spans)


def checked(path, expected):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError("unexpected source hash: " + str(path))
    return data


def parse_log(path):
    rows = {}
    data = path.read_bytes()
    for line in data.decode("utf-8", errors="strict").splitlines():
        match = PATTERN.fullmatch(line)
        if not match:
            continue
        handle = int(match[1], 16)
        if handle in rows:
            raise ValueError("duplicate FIELD identity")
        rows[handle] = (match[2], match[3], match[4])
    return rows, hashlib.sha256(data).hexdigest()


def compare(source, oda, baseline, patched):
    checked(source, SOURCE_SHA)
    records = spans.span.records_from_dxf(checked(oda, ODA_SHA))
    selected = spans.selected_fields(records)
    old, old_sha = parse_log(baseline)
    new, new_sha = parse_log(patched)
    if set(old) != set(selected) or set(new) != set(selected):
        raise ValueError("FIELD identity set differs")
    for handle, (_, target, _, _, _) in selected.items():
        expected = f"{target:X}"
        if old[handle] != ("Handle", "null", expected):
            raise ValueError(f"unexpected baseline for FIELD {handle:X}")
        if new[handle] != ("Handle", expected, expected):
            raise ValueError(f"target mismatch for FIELD {handle:X}")
    return {"sourceSha256": SOURCE_SHA, "odaDxfSha256": ODA_SHA,
            "baselineLogSha256": old_sha, "patchedLogSha256": new_sha,
            "fieldCount": len(selected), "baselineNullTargets": len(old),
            "patchedMatchingTargets": len(new),
            "scope": "peer graph agreement only; not independent native or wire-schema proof"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--oda-dxf", type=Path, required=True)
    parser.add_argument("--baseline-log", type=Path, required=True)
    parser.add_argument("--patched-log", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = compare(args.source, args.oda_dxf, args.baseline_log, args.patched_log)
    except (OSError, UnicodeError, ValueError) as error:
        parser.exit(1, f"FIELD peer comparison: FAIL: {error}\n")
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
