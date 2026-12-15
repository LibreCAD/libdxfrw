#!/usr/bin/env python3
"""Check the selected external AC1024 MINSERT with independent LibreDWG tools.

This checks decoded values and graph membership, not physical bit/role identity.
The source is a locally authored DXF converted by ODA; no DWG is redistributed.
"""

import hashlib
import json
import pathlib
import subprocess
import sys
import tempfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def run(argv):
    result = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            universal_newlines=True, check=False)
    if result.returncode:
        raise RuntimeError("command failed (%d): %s\n%s\n%s" %
                           (result.returncode, argv[0], result.stdout, result.stderr))


def one(rows, key, value):
    matches = [row for row in rows if row.get(key) == value]
    require(len(matches) == 1, "expected exactly one %s=%s" % (key, value))
    return matches[0]


def ref(value, role, target):
    return isinstance(value, list) and len(value) >= 3 and value[0] == role and value[-1] == target


def verify_source(path):
    with path.open(encoding="utf-8") as stream:
        data = json.load(stream)
    rows = data["OBJECTS"]
    model = one([r for r in rows if r.get("object") == "BLOCK_HEADER"], "name", "*Model_Space")
    block = one([r for r in rows if r.get("object") == "BLOCK_HEADER"], "name", "M_ARRAY")
    insert = one(rows, "entity", "MINSERT")
    lines = [r for r in rows if r.get("entity") == "LINE"]
    require(len(lines) == 2, "expected exactly two LINE entities")
    block_line = one(lines, "handle", [0, 1, 141])
    model_line = one(lines, "handle", [0, 1, 144])
    require(model["handle"][-1] == 23 and block["handle"][-1] == 138,
            "block record handles differ")
    require([r[-1] for r in model["entities"]] == [142, 144]
            and all(r[0] == 3 for r in model["entities"]), "model membership differs")
    require(len(block["entities"]) == 1 and ref(block["entities"][0], 3, 141),
            "named block membership differs")
    require(ref(block_line["ownerhandle"], 4, 138), "block LINE owner differs")
    require(block_line["start"] == [0, 0, 0] and block_line["end"] == [2, 1, 0],
            "block LINE geometry differs")
    require(model_line["start"] == [21, 22, 0] and model_line["end"] == [23, 24, 0],
            "following model LINE geometry differs")
    require(insert["handle"][-1] == 142 and insert["entmode"] == 2
            and model_line["entmode"] == 2 and ref(insert["block_header"], 5, 138),
            "model or insert block reference differs")
    require(insert["ins_pt"] == [11, 12, 0] and insert["scale"] == [1, 1, 1]
            and insert["rotation"] == 0 and insert["extrusion"] == [0, 0, 1]
            and insert["col_spacing"] == 4.5 and insert["row_spacing"] == 5.5,
            "decoded MINSERT state differs")


def dxf_records(path):
    lines = path.read_text(encoding="latin-1").splitlines()
    require(len(lines) % 2 == 0, "incomplete DXF group pair")
    records = []
    for index in range(0, len(lines), 2):
        try:
            code = int(lines[index].strip())
        except ValueError as exc:
            raise ValueError("invalid DXF group code") from exc
        value = lines[index + 1].strip()
        if code == 0:
            records.append([(code, value)])
        elif records:
            records[-1].append((code, value))
    return records


def verify_projection(path):
    records = dxf_records(path)
    inserts = [row for row in records if row[0] == (0, "INSERT")]
    require(len(inserts) == 1, "expected one projected INSERT")
    groups = {}
    for code, value in inserts[0][1:]:
        groups.setdefault(code, []).append(value)

    def group(code, default=None):
        values = groups.get(code, [])
        require(len(values) <= 1, "duplicate INSERT group %d" % code)
        return values[0] if values else default

    require(group(5) == "8E" and group(330) == "17" and group(2) == "M_ARRAY",
            "projected INSERT identity differs")
    require(int(group(70, "1")) == 4 and int(group(71, "1")) == 3
            and float(group(44, "0")) == 4.5 and float(group(45, "0")) == 5.5,
            "projected MINSERT grid differs")
    require([float(group(c, "0")) for c in (10, 20, 30)] == [11, 12, 0]
            and [float(group(c, "1")) for c in (41, 42, 43)] == [1, 1, 1]
            and float(group(50, "0")) == 0, "projected INSERT transform differs")


def main():
    require(len(sys.argv) == 6, "usage: verifier DWGREAD DWG2DXF SOURCE SCRATCH_DIR EXPECTED_SHA256")
    dwgread, dwg2dxf, source, scratch, expected = sys.argv[1:]
    require(len(expected) == 64 and all(c in "0123456789abcdef" for c in expected),
            "expected SHA-256 must be 64 lowercase hexadecimal characters")
    source = pathlib.Path(source)
    require(hashlib.sha256(source.read_bytes()).hexdigest() == expected,
            "unexpected external witness SHA-256")
    scratch = pathlib.Path(scratch)
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="minsert-oracle-", dir=str(scratch)) as tmp:
        decoded = pathlib.Path(tmp) / "source.json"
        projected = pathlib.Path(tmp) / "source.dxf"
        run([dwgread, "-O", "JSON", "-o", str(decoded), str(source)])
        verify_source(decoded)
        run([dwg2dxf, "-o", str(projected), str(source)])
        verify_projection(projected)
    print("LibreDWG selected AC1024 MINSERT graph and array projection: PASS")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError, RuntimeError) as error:
        print("MINSERT independent check failed: %s" % error, file=sys.stderr)
        sys.exit(1)
