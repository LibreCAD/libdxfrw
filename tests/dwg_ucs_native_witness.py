#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check native ODA resaves of libdxfrw UCS table records."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from dwg_ucs_oda_witness import VERSIONS, compare


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--oda-converter", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-ucs-native-") as root:
        source, target = (Path(root) / name for name in ("in", "out"))
        source.mkdir()
        target.mkdir()
        subprocess.run([args.writer, str(source)], check=True, timeout=90)
        for _, _, version in VERSIONS:
            path = source / (version + ".dwg")
            if path.read_bytes()[:6] != version.encode():
                raise ValueError(f"{path}: wrong DWG version")
            compare(path, args.reader, args.dwgread, named_reference=True)
        subprocess.run([args.oda_converter, str(source), str(target), "ACAD2018",
                        "DWG", "0", "1"], check=True, timeout=180, capture_output=True)
        for _, _, version in VERSIONS:
            path = target / (version + ".dwg")
            if not path.is_file() or path.with_suffix(".dwg.err").exists():
                raise ValueError(f"ODA rejected {version}")
            compare(path, args.reader, args.dwgread, named_reference=True)
    print("Six DWG versions: UCS fields and base/named references survive ODA resave")


if __name__ == "__main__":
    main()
