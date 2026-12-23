#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check multiline ATTRIB host and embedded styles with ODA."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def attributes(path):
    result, record = {}, []

    def consume():
        if not record or record[0] != (0, "ATTRIB"):
            return
        marker = next(i for i, (code, _) in enumerate(record) if code == 101)
        host, nested = dict(record[:marker]), dict(record[marker + 1:])
        tag = host[2]
        if tag in result:
            raise AssertionError((path, "duplicate attribute", tag))
        result[tag] = (host[1], host[7], nested[1], nested[7])

    with path.open(encoding="utf-8", errors="strict") as stream:
        while True:
            code, value = stream.readline(), stream.readline()
            if not code and not value:
                break
            if not code or not value:
                raise ValueError("unpaired DXF group")
            code, value = int(code.strip()), value.rstrip("\r\n")
            if code == 0:
                consume()
                record = []
            record.append((code, value))
    consume()
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-writer", required=True)
    parser.add_argument("--oda", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="libdxfrw-mtext-style-") as directory:
        root = Path(directory)
        for name in ("input", "resaved", "direct-dxf", "resaved-dxf"):
            (root / name).mkdir()
        subprocess.run([args.fixture_writer, "--output", str(root / "input/control.dwg")],
                       check=True, timeout=60)

        def convert(source, destination, kind):
            subprocess.run([args.oda, str(root / source), str(root / destination),
                            "ACAD2018", kind, "0", "1", "*.dwg"],
                           check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           timeout=120)
            extension = ".dwg" if kind == "DWG" else ".dxf"
            if not (root / destination / ("control" + extension)).is_file():
                raise AssertionError((source, destination, "missing ODA output"))

        convert("input", "resaved", "DWG")
        convert("input", "direct-dxf", "DXF")
        convert("resaved", "resaved-dxf", "DXF")
        expected = {f"TAG{i}": ("fallback", "ISO3098", f"embedded{i}", "NESTED_STYLE")
                    for i in range(3)}
        for name in ("direct-dxf", "resaved-dxf"):
            actual = attributes(root / name / "control.dxf")
            if actual != expected:
                raise AssertionError((name, actual, expected))


if __name__ == "__main__":
    main()
