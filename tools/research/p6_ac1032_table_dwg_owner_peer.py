#!/usr/bin/env python3
"""Check selected AC1032 TABLE graph edges through a pinned LibreDWG version.

This uses a peer JSON interpretation of one hash-bound source. It does not
establish native API state, all object payloads, or export eligibility.
"""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

SOURCE_SHA = "348b4f0a33c4d97d1a78a695b189a0a6223a43fd64c0615f3b7a5e967c9224c8"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def validate(data):
    if data.get("created_by") != "LibreDWG 0.14" or data.get("FILEHEADER", {}).get("version") != "AC1032":
        raise ValueError("unexpected peer or source version")
    objects = {}
    for obj in data.get("OBJECTS", []):
        handle = obj.get("handle", [])
        if len(handle) < 3:
            raise ValueError("object without a peer handle")
        key = handle[2]
        if key in objects:
            raise ValueError("duplicate peer object handle")
        objects[key] = obj
    classes = {row["number"]: row["dxfname"] for row in data.get("CLASSES", [])}
    if (classes.get(508), classes.get(509), classes.get(510)) != ("ACAD_TABLE", "TABLECONTENT", "TABLEGEOMETRY"):
        raise ValueError("unexpected dynamic class map")
    table, content, geometry, dictionary, xrecord = (objects[h] for h in (0x7C, 0x9B, 0x9C, 0x9D, 0x9E))
    if table.get("type") != 508 or table.get("xdicobjhandle") != [3, 1, 0x9D, 0x9D]:
        raise ValueError("table extension dictionary mismatch")
    if dictionary.get("object") != "DICTIONARY" or dictionary.get("ownerhandle") != [12, 1, 0x21, 0x7C]:
        raise ValueError("dictionary owner mismatch")
    if dictionary.get("items") != {"ACAD_XREC_ROUNDTRIP": [2, 1, 0x9E, 0x9E]}:
        raise ValueError("dictionary entry mismatch")
    if xrecord.get("object") != "XRECORD" or xrecord.get("ownerhandle") != [8, 0, 0, 0x9D]:
        raise ValueError("XRECORD owner mismatch")
    if xrecord.get("reactors") != [[4, 1, 0x9D, 0x9D]]:
        raise ValueError("XRECORD reactor mismatch")
    xdata = xrecord.get("xdata", [])
    if [item for item in xdata if item[0] in (102, 360, 361)] != [
            [102, "ACAD_ROUNDTRIP_2008_TABLE_ENTITY"], [360, 0x9B], [361, 0x9C]]:
        raise ValueError("XRECORD target mismatch")
    if content.get("type") != 509 or content.get("ownerhandle") != [10, 1, 3, 0x9E]:
        raise ValueError("TABLECONTENT owner mismatch")
    if geometry.get("type") != 510 or geometry.get("ownerhandle") != [10, 1, 2, 0x9E]:
        raise ValueError("TABLEGEOMETRY owner mismatch")
    # Recompute the peer's relative targets under ODA v5.4.1 §2.13.
    if 0x9D - 0x21 != 0x7C or 0x9E - 1 != 0x9D or 0x9B + 3 != 0x9E or 0x9C + 2 != 0x9E:
        raise ValueError("relative reference arithmetic mismatch")
    return {"table": "7C", "extensionDictionary": "9D", "roundtripXrecord": "9E",
            "content": "9B", "geometry": "9C", "relativeReferenceCodes": ["C", "8", "A", "A"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--dwgread", required=True, type=Path)
    args = parser.parse_args()
    source, program = args.source.resolve(strict=True), args.dwgread.resolve(strict=True)
    source_bytes = source.read_bytes()
    if sha(source_bytes) != SOURCE_SHA or source_bytes[:6] != b"AC1032":
        raise ValueError("source hash or version mismatch")
    version = subprocess.run([str(program), "--version"], capture_output=True, text=True, check=True, timeout=30)
    if version.stdout.splitlines()[0].strip() != "dwgread 0.14":
        raise ValueError("expected LibreDWG 0.14")
    with tempfile.TemporaryDirectory(prefix="table-dwg-owner-") as temp:
        output = Path(temp) / "peer.json"
        run = subprocess.run([str(program), "-O", "JSON", "-o", str(output), str(source)],
                             capture_output=True, text=True, timeout=120)
        if run.returncode or not output.is_file():
            raise RuntimeError("peer decode failed: " + run.stderr[-2000:])
        raw = output.read_bytes()
        data = json.loads(raw)
        result = validate(data)
        for handle, field in ((0x7C, "xdicobjhandle"), (0x9D, "ownerhandle"),
                              (0x9E, "ownerhandle"), (0x9B, "ownerhandle"), (0x9C, "ownerhandle")):
            altered = copy.deepcopy(data)
            obj = next(o for o in altered["OBJECTS"] if o["handle"][2] == handle)
            obj[field][-1] ^= 1
            try:
                validate(altered)
            except ValueError:
                pass
            else:
                raise ValueError("mutated reference was accepted")
        for kind in ("dictionaryEntry", "xrecordTarget", "xrecordReactor"):
            altered = copy.deepcopy(data)
            obj = next(o for o in altered["OBJECTS"]
                       if o["handle"][2] == (0x9D if kind == "dictionaryEntry" else 0x9E))
            if kind == "dictionaryEntry":
                obj["items"]["ACAD_XREC_ROUNDTRIP"][-1] ^= 1
            elif kind == "xrecordTarget":
                next(item for item in obj["xdata"] if item[0] == 360)[1] ^= 1
            else:
                obj["reactors"][0][-1] ^= 1
            try:
                validate(altered)
            except ValueError:
                pass
            else:
                raise ValueError("mutated graph edge was accepted")
        if validate(data) != result:
            raise ValueError("corrected-input retry changed")
        print(json.dumps({"ok": True, "sourceSha256": SOURCE_SHA, "peerVersion": "0.14",
                          "peerExecutableSha256": sha(program.read_bytes()), "peerJsonSha256": sha(raw),
                          "applicationVersion": data.get("AppInfo", {}).get("version"),
                          "negativeAndRetry": "passed", "graph": result}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
