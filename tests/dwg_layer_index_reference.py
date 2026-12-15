#!/usr/bin/env python3
"""Check generated LAYER_INDEX fields with an independent LibreDWG decoder."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    versions = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
    with tempfile.TemporaryDirectory(prefix="layer-index-oracle-") as directory:
        for index, version in enumerate(versions):
            path = Path(directory) / (version + ".dwg")
            subprocess.run([args.probe, "--emit", str(path), str(index)],
                           check=True, timeout=60)
            if path.read_bytes()[:6] != version.encode("ascii"):
                raise ValueError(f"{version}: wrong DWG version")
            result = subprocess.run([args.dwgread, "-O", "minJSON", str(path)],
                                    check=True, capture_output=True, timeout=60)
            data = json.loads(result.stdout)
            records = [obj for obj in data["OBJECTS"] if obj.get("object") == "LAYER_INDEX"]
            if len(records) != 1:
                raise ValueError(f"{version}: expected one LAYER_INDEX")
            obj = records[0]
            if (obj["handle"][-1] != 0x700 or obj["ownerhandle"][0] != 4
                    or obj["ownerhandle"][-1] != 0x17
                    or obj["last_updated"] != [2450000, 21600000]):
                raise ValueError(f"{version}: incorrect object identity or timestamp")
            if any(entry["handle"][0] != 5 for entry in obj["entries"]):
                raise ValueError(f"{version}: incorrect hard pointer role")
            entries = [(entry["numlayers"], entry["name"], entry["handle"][-1])
                       for entry in obj["entries"]]
            if entries != [(17, "First", 0x701), (29, "Second", 0x702)]:
                raise ValueError(f"{version}: incorrect entries: {entries!r}")


if __name__ == "__main__":
    main()
