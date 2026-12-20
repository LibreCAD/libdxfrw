#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned TABLESTYLE source fields with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile

HASHES = {
    "2000": "34574244d7556d1ef7b437443d9b3d1ad8662e1c669c42d80cff6a8a19799be9",
    "2004": "e72d5e86d5d36d64b08822fb25a46079f592fd895a6157b1b8d9b07775e06108",
    "2007": "fe2d27229f67ae801b64cc01b50d4f7cdf53770de3e23640be9c24a14de5bc12",
    "2010": "457fb3d06cacd16dd945b7342651bebdefde03d7eca0d1bd5743c6730e436634",
    "2013": "ce80953e4881899cde8c42b97919feb2697259554ca54dc4005b19068a12c18f",
    "2018": "7bc7721224003062b237845842b7a976e46771c37eba6833b9ed3712e7a5a65a",
}

def equal(a, b):
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)
    return a == b

def check(actual, source, year):
    expected = {"handle": source["handle"][-1], "owner": source["ownerhandle"][-1],
                "name": source["name"], "r24": int(int(year) >= 2010)}
    if int(year) < 2010:
        expected.update(flow=source["flow_direction"], flags=source["flags"],
                        horizontal=source["horiz_cell_margin"], vertical=source["vert_cell_margin"],
                        title=source["is_title_suppressed"], header=source["is_header_suppressed"],
                        cells=[])
        expected["rows"] = [
            [source[f"{kind}_rowstyle.text_style"][-1],
             source[f"{kind}_rowstyle.text_height"], source[f"{kind}_rowstyle.text_alignment"],
             source[f"{kind}_rowstyle.has_bgcolor"],
             sum(f"{kind}_rowstyle.{border}_border.linewt" in source
                 for border in ("top", "hor", "bot", "left", "vert", "right"))]
            for kind in ("data", "title", "header")]
    else:
        expected.update(class_version=source["unknown_rc"], unknown1=source["unknown_bl1"],
                        unknown2=source["unknown_bl2"], rows=[],
                        table_type=source["sty.cellstyle.type"],
                        table_vertical=source["sty.cellstyle.vert_margin"],
                        table_horizontal=source["sty.cellstyle.horiz_margin"])
        expected["cells"] = [
            [c["id"], c["cellstyle.type"], c["type"], c["name"], c["cellstyle.vert_margin"],
             c["cellstyle.horiz_margin"], c["cellstyle.num_borders"], c["cellstyle.content_layout"],
             c["cellstyle.merge_flags"], c["cellstyle.property_override_flags"],
             c["cellstyle.content_format.value_data_type"], c["cellstyle.content_format.cell_alignment"],
             c["cellstyle.content_format.text_height"]]
            for c in source["cellstyles"]]
    for key, value in expected.items():
        if key not in actual or not equal(actual[key], value):
            raise ValueError(f"{year}: {key} differs: {actual.get(key)!r} vs {value!r}")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--dir", required=True, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        for year, digest in HASHES.items():
            path = args.dir / f"example_{year}.dwg"
            if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError(f"{year}: source hash differs")
            output = Path(tmp) / "reference.json"
            subprocess.run([args.dwgread, "-O", "minJSON", "-o", str(output), str(path)],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            reference = json.loads(output.read_text())["OBJECTS"]
            sources = [o for o in reference if o.get("object") == "TABLESTYLE"]
            result = subprocess.run([args.probe, str(path)], check=True, capture_output=True, text=True)
            actual = [json.loads(line) for line in result.stdout.splitlines()]
            if len(sources) != 1 or len(actual) != 1:
                raise ValueError(f"{year}: expected one TABLESTYLE")
            check(actual[0], sources[0], year)
    print("Six pinned TABLESTYLE source records match LibreDWG")

if __name__ == "__main__":
    main()
