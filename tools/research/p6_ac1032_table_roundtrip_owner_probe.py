#!/usr/bin/env python3
"""Verify a bounded TABLE-to-TABLECONTENT chain in a pinned paired ASCII DXF.

This checks DXF physical records only. It does not establish the original DWG
handle graph, producer API state, output semantics, or format support.
"""
import argparse
import hashlib
import json
from pathlib import Path

DWG_SHA = "348b4f0a33c4d97d1a78a695b189a0a6223a43fd64c0615f3b7a5e967c9224c8"
DXF_SHA = "9f35b9edeeba207db905e59fb2642effdc72ae2438519e4f821f85473564b7e2"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def records(data):
    lines = data.decode("utf-8").splitlines()
    if len(lines) % 2:
        raise ValueError("incomplete ASCII group")
    result, current = [], None
    for index in range(0, len(lines), 2):
        code, value = int(lines[index].strip()), lines[index + 1].strip()
        if code == 0:
            if current is not None:
                result.append(current)
            current = [(code, value)]
        elif current is None:
            raise ValueError("unframed group")
        else:
            current.append((code, value))
    if current is not None:
        result.append(current)
    return result


def outer(record):
    result, depth = [], 0
    for code, value in record:
        if code == 102 and value.startswith("{"):
            depth += 1
        elif code == 102 and value == "}":
            if not depth:
                raise ValueError("unmatched group 102 closure")
            depth -= 1
        elif not depth:
            result.append((code, value))
    if depth:
        raise ValueError("unclosed group 102 scope")
    return result


def identity(record):
    matches = [value for code, value in outer(record) if code == 5]
    return matches[0] if matches else None


def one(values, expected):
    if values != [expected]:
        raise ValueError("unexpected source reference")


def check(rows):
    def find(kind, handle):
        matches = [row for row in rows if row[0] == (0, kind) and identity(row) == handle]
        if len(matches) != 1:
            raise ValueError("missing or ambiguous record")
        return matches[0]

    tables = [identity(row) for row in rows if row[0] == (0, "ACAD_TABLE")]
    contents = [identity(row) for row in rows if row[0] == (0, "TABLECONTENT")]
    geometries = [identity(row) for row in rows if row[0] == (0, "TABLEGEOMETRY")]
    if tables != ["7A", "7C"] or contents != ["9B"] or geometries != ["9C"]:
        raise ValueError("unexpected file-order inventory")
    first, second = find("ACAD_TABLE", "7A"), find("ACAD_TABLE", "7C")
    if (102, "{ACAD_XDICTIONARY") in first:
        raise ValueError("first table has an extension dictionary")
    marker = second.index((102, "{ACAD_XDICTIONARY"))
    if second[marker + 1:marker + 3] != [(360, "AC"), (102, "}")]:
        raise ValueError("unexpected table extension dictionary")
    dictionary = outer(find("DICTIONARY", "AC"))
    one([v for c, v in dictionary if c == 330], "7C")
    key = dictionary.index((3, "ACAD_XREC_ROUNDTRIP"))
    if dictionary[key + 1] != (360, "AD"):
        raise ValueError("unexpected roundtrip dictionary entry")
    xrecord = outer(find("XRECORD", "AD"))
    one([v for c, v in xrecord if c == 330], "AC")
    marker = xrecord.index((102, "ACAD_ROUNDTRIP_2008_TABLE_ENTITY"))
    if xrecord[marker + 1] != (360, "9B"):
        raise ValueError("unexpected TABLECONTENT target")
    one([v for c, v in xrecord if c == 361], "9C")
    for kind, handle in (("TABLECONTENT", "9B"), ("TABLEGEOMETRY", "9C")):
        prefix = outer(find(kind, handle))
        # The owner is the first outer 330; later 330s can be cell references.
        owners = [v for c, v in prefix if c == 330]
        if not owners or owners[0] != "AD":
            raise ValueError("unexpected object owner")
    return {"tableOrder": tables, "contentOrder": contents, "geometryOrder": geometries,
            "edges": ["7C -extension-> AC", "AC -ACAD_XREC_ROUNDTRIP-> AD",
                      "AD -360-> 9B", "AD -361-> 9C", "9B -owner-> AD", "9C -owner-> AD"],
            "fileOrderComparison": "first TABLE 7A would be compared to sole TABLECONTENT 9B; the DXF graph associates 9B with second TABLE 7C"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dwg", type=Path)
    parser.add_argument("dxf", type=Path)
    args = parser.parse_args()
    dwg, dxf = args.dwg.read_bytes(), args.dxf.read_bytes()
    if digest(dwg) != DWG_SHA or digest(dxf) != DXF_SHA:
        raise ValueError("source hash mismatch")
    rows = records(dxf)
    result = check(rows)
    # Mutate each internal edge in memory; the original must still pass.
    for kind, handle, old, new in (("DICTIONARY", "AC", (360, "AD"), (360, "FF")),
                                    ("XRECORD", "AD", (360, "9B"), (360, "FF")),
                                    ("TABLECONTENT", "9B", (330, "AD"), (330, "FF"))):
        altered = [list(row) for row in rows]
        row = next(row for row in altered if row[0] == (0, kind) and identity(row) == handle)
        row[row.index(old)] = new
        try:
            check(altered)
        except ValueError:
            pass
        else:
            raise ValueError("damaged edge was accepted")
    if check(rows) != result:
        raise ValueError("corrected-input retry changed")
    print(json.dumps({"ok": True, "dwgSha256": DWG_SHA, "dxfSha256": DXF_SHA,
                      "dxfOnly": True, "negativeAndRetry": "passed", **result}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
