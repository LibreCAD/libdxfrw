#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned TABLESTYLE source fields with LibreDWG."""
import argparse
import copy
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

def color_details(color):
    # Compare the serialized method and the payload for methods whose
    # interpretation is represented by the reader.
    packed = int(color["rgb"], 16)
    method = packed >> 24
    payload = packed & 0xffffff if method in (0xc2, 0xc3, 0xc8) else -1
    return [method, payload]


def style_details(source, prefix):
    def field(name):
        return source.get(prefix + name)

    fmt = "cellstyle.content_format."
    borders = [
        [border["index_mask"], border["border_overrides"], border["border_type"],
         border["linewt"], border["ltype"][-1], border["visible"],
         border["double_line_spacing"], color_details(border["color"])]
        for border in (field("cellstyle.borders") or [])
    ]
    return [
        field("id"), field("cellstyle.type"), field("type"), field("name"),
        bool(field("cellstyle.data_flags")), field("cellstyle.property_override_flags"),
        field("cellstyle.merge_flags"), field("cellstyle.content_layout"),
        field(fmt + "property_override_flags"), field(fmt + "property_flags"),
        field(fmt + "value_data_type"), field(fmt + "value_unit_type"),
        field(fmt + "value_format_string"), field(fmt + "rotation"),
        field(fmt + "block_scale"), field(fmt + "cell_alignment"),
        (field(fmt + "text_style") or [0])[-1], field(fmt + "text_height"),
        field("cellstyle.margin_override_flags"), field("cellstyle.vert_margin"),
        field("cellstyle.horiz_margin"), field("cellstyle.bottom_margin"),
        field("cellstyle.right_margin"), field("cellstyle.margin_horiz_spacing"),
        field("cellstyle.margin_vert_spacing"), borders,
        color_details(field("cellstyle.bg_color")),
        color_details(field(fmt + "content_color")),
    ]


def row_details(source, kind):
    def field(name, default=None):
        return source.get(kind + "_rowstyle." + name, default)

    borders = [
        [1 << index, field(border + "_border.linewt"),
         field(border + "_border.visible"), color_details(field(border + "_border.color"))]
        for index, border in enumerate(("top", "hor", "bot", "left", "vert", "right"))
    ]
    return [
        field("text_style")[-1], field("text_height"), field("text_alignment"),
        field("has_bgcolor"), field("data_type", 0), field("unit_type", 0),
        field("format_string", ""), color_details(field("text_color")),
        color_details(field("fill_color")), borders,
    ]


def difference(actual, expected, path=""):
    if equal(actual, expected):
        return None
    if isinstance(actual, list) and isinstance(expected, list):
        if len(actual) != len(expected):
            return f"{path} length {len(actual)} vs {len(expected)}"
        for index, (left, right) in enumerate(zip(actual, expected)):
            result = difference(left, right, f"{path}[{index}]")
            if result:
                return result
    return f"{path}: {actual!r} vs {expected!r}"


def check(actual, source, year):
    expected = {"handle": source["handle"][-1], "owner": source["ownerhandle"][-1],
                "name": source["name"], "r24": int(int(year) >= 2010)}
    if int(year) < 2010:
        expected.update(flow=source["flow_direction"], flags=source["flags"],
                        horizontal=source["horiz_cell_margin"], vertical=source["vert_cell_margin"],
                        title=source["is_title_suppressed"], header=source["is_header_suppressed"],
                        row_count=3, cell_count=0)
        expected["details"] = [
            None, [], [row_details(source, kind) for kind in ("data", "title", "header")]]
    else:
        expected.update(class_version=source["unknown_rc"], unknown1=source["unknown_bl1"],
                        unknown2=source["unknown_bl2"], row_count=0,
                        cell_count=len(source["cellstyles"]))
        expected["details"] = [
            style_details(source, "sty."),
            [style_details(cell, "") for cell in source["cellstyles"]], []]
    for key, value in expected.items():
        if key not in actual or not equal(actual[key], value):
            raise ValueError(f"{year}: {key}{difference(actual.get(key), value) or ' missing'}")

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
            altered = copy.deepcopy(sources[0])
            if int(year) < 2010:
                altered["data_rowstyle.top_border.linewt"] += 1
            else:
                altered["cellstyles"][0]["cellstyle.borders"][0]["linewt"] += 1
            try:
                check(actual[0], altered, year)
            except ValueError as error:
                if "details" not in str(error):
                    raise
            else:
                raise ValueError(f"{year}: nested border mutation was not detected")
    print("Six pinned TABLESTYLE source records match LibreDWG")

if __name__ == "__main__":
    main()
