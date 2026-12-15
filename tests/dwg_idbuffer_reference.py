#!/usr/bin/env python3
"""Check generated IDBUFFER fields with the independent LibreDWG decoder."""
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
    with tempfile.TemporaryDirectory(prefix="idbuffer-oracle-") as directory:
        for index, version in enumerate(versions):
            path = Path(directory) / (version + ".dwg")
            subprocess.run([args.probe, "--emit", str(path), str(index)],
                           check=True, timeout=60)
            if path.read_bytes()[:6] != version.encode("ascii"):
                raise ValueError(f"{version}: wrong DWG version")
            result = subprocess.run([args.dwgread, "-O", "minJSON", str(path)],
                                    check=True, capture_output=True, timeout=60)
            records = [obj for obj in json.loads(result.stdout)["OBJECTS"]
                       if obj.get("object") == "IDBUFFER"]
            if len(records) != 1:
                raise ValueError(f"{version}: expected one IDBUFFER")
            obj = records[0]
            if (obj["handle"][-1] != 0x710 or obj["ownerhandle"][0] != 4
                    or obj["ownerhandle"][-1] != 0x17 or obj["unknown"] != 0):
                raise ValueError(f"{version}: incorrect identity or class version")
            refs = obj["obj_ids"]
            if ([ref[0] for ref in refs] != [4, 4, 4]
                    or [ref[-1] for ref in refs] != [0x701, 0x702, 0x701]):
                raise ValueError(f"{version}: incorrect ordered soft pointers")


if __name__ == "__main__":
    main()
