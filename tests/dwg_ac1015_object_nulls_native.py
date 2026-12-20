#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check R2000 user layer and nested XRECORD ownership before and after ODA resave."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def check(path, dwgread, version):
    with path.open("rb") as stream:
        if stream.read(6) != version:
            raise ValueError(f"wrong DWG version in {path}")
    result = subprocess.run([dwgread, "-O", "JSON", str(path)], check=True,
                            capture_output=True, timeout=60)
    objects = json.loads(result.stdout)["OBJECTS"]
    root, = [o for o in objects if o.get("object") == "DICTIONARY" and o["handle"][-1] == 12]
    dictionary, = [o for o in objects if o.get("object") == "DICTIONARY" and o["handle"][-1] == 256]
    record, = [o for o in objects if o.get("object") == "XRECORD" and o["handle"][-1] == 257]
    if (root["items"]["EXTRA"][-1] != 256 or dictionary["ownerhandle"][-1] != 12
            or dictionary["items"]["RECORD"][-1] != 257 or record["ownerhandle"][-1] != 256
            or record["xdata"] != [[1, "Payload"]]):
        raise ValueError(f"incorrect dictionary and XRECORD graph in {path}")
    layer, = [o for o in objects if o.get("object") == "LAYER" and o["name"] == "Witness"]
    color = layer["color"]
    if (layer["ownerhandle"][-1] != 2 or layer["ltype"][-1] != 17
            or layer["xref"] != [5, 0, 0, 0]
            or (version == b"AC1015" and layer["plotstyle"] != [5, 0, 0, 0])
            or (color if isinstance(color, int) else int(color["rgb"], 16)) not in (5, 0xC3000005)):
        raise ValueError(f"incorrect user layer in {path}")
    return layer["handle"][-1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda-converter", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-object-nulls-") as directory:
        source, target = (Path(directory) / folder for folder in ("in", "out"))
        source.mkdir()
        target.mkdir()
        subprocess.run([args.writer, str(source / "objects.dwg")], check=True, timeout=30)
        handle = check(source / "objects.dwg", args.dwgread, b"AC1015")
        subprocess.run([args.oda_converter, str(source), str(target), "ACAD2018",
                        "DWG", "0", "0", "*.dwg"], check=True, capture_output=True, timeout=120)
        if (target / "objects.dwg.err").exists() or not (target / "objects.dwg").is_file():
            raise ValueError("ODA rejected the AC1015 drawing")
        if check(target / "objects.dwg", args.dwgread, b"AC1032") != handle:
            raise ValueError("ODA changed the layer handle")


if __name__ == "__main__":
    main()
