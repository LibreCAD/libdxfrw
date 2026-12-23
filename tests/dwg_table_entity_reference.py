#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare bounded AutoCAD 2007 TABLE projections with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess

WITNESSES = {
    "7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1":
        ("blocks_and_tables_-_metric.dwg", (165230, 174452)),
    "3c95e8a82d5c8c251483fabc61efa8ca904f4e4bc8c2fce4786d74e812284d07":
        ("blocks_and_tables_-_imperial.dwg", (155421, 160340)),
}


def reference(objects):
    records = {}
    for obj in objects:
        if obj.get("entity") != "TABLE":
            continue
        key = obj["handle"][2]
        if key in records:
            raise ValueError(f"duplicate TABLE {key:x}")
        cells = iter(obj["cells"])
        rows = []
        for height in obj["row_heights"]:
            row = []
            for _ in obj["col_widths"]:
                cell = next(cells)
                raw = bytes.fromhex(cell.get("value.data_date", ""))
                # These witnesses contain one kGeneral UTF-16LE value per cell.
                if cell["type"] != 1 or cell["value.data_type"] != 512:
                    raise ValueError("unexpected cell profile")
                text = raw.decode("utf-16le").rstrip("\0")
                row.append([cell["type"], cell["flags"],
                            cell["is_merged_value"], cell["is_autofit_flag"],
                            cell["merged_width_flag"], cell["merged_height_flag"],
                            cell["rotation"], cell["text_style"][2],
                            [[1, text.encode().hex(), cell["value.format_flags"], 512,
                              cell.get("value.data_size", 0), cell["value.unit_type"],
                              raw.hex()]]])
            rows.append([height, row])
        if next(cells, None) is not None:
            raise ValueError("extra oracle cells")
        records[key] = {"handle": key, "complete": 1, "block": obj["block_header"][2],
                        "style": obj["tablestyle"][2], "flag": obj["flag_for_table_value"],
                        "direction": obj["horiz_direction"], "columns": obj["col_widths"],
                        "rows": rows}
    return records


def equal(actual, expected):
    if isinstance(expected, float):
        return isinstance(actual, (int, float)) and math.isclose(
            actual, expected, rel_tol=1e-12, abs_tol=1e-12)
    if isinstance(expected, list):
        return isinstance(actual, list) and len(actual) == len(expected) and all(
            equal(a, b) for a, b in zip(actual, expected))
    if isinstance(expected, dict):
        return isinstance(actual, dict) and actual.keys() == expected.keys() and all(
            equal(actual[k], v) for k, v in expected.items())
    return actual == expected


def compare(actual, expected):
    if actual.keys() != expected.keys():
        raise ValueError("TABLE identities differ")
    for key, record in expected.items():
        for field, value in record.items():
            if not equal(actual[key].get(field), value):
                raise ValueError(f"TABLE {key:x}: {field} differs")


def self_test():
    expected = {1: {"rows": [[2.0, [[1, "61"]]]]}}
    compare(expected, expected)
    for changed in ({}, {1: {"rows": [[2.1, [[1, "61"]]]]}},
                    {1: {"rows": [[2.0, [[1, "62"]]]]}}):
        try:
            compare(changed, expected)
        except ValueError:
            continue
        raise ValueError("comparator accepted a changed TABLE")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe")
    parser.add_argument("--dwgread")
    parser.add_argument("--dir", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    self_test()
    if args.self_test:
        return
    if not (args.probe and args.dwgread and args.dir):
        parser.error("--probe, --dwgread and --dir are required")
    for digest, (name, handles) in WITNESSES.items():
        path = args.dir / name
        data = path.read_bytes()
        if data[:6] != b"AC1021" or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"{name}: witness identity differs")
        oracle = subprocess.run([args.dwgread, "-O", "minJSON", str(path)],
                                check=True, capture_output=True, timeout=90)
        expected = reference(json.loads(oracle.stdout)["OBJECTS"])
        if set(expected) != set(handles):
            raise ValueError(f"{name}: unexpected TABLE identities")
        result = subprocess.run([args.probe, str(path)], check=True,
                                capture_output=True, text=True, timeout=90)
        actual = {}
        for line in result.stdout.splitlines():
            record = json.loads(line)
            if record["handle"] in actual:
                raise ValueError("duplicate callback")
            actual[record["handle"]] = record
        compare(actual, expected)
        print(f"{name}: {len(expected)} TABLEs matched")


if __name__ == "__main__":
    main()
