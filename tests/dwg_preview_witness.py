#!/usr/bin/env python3
"""Compare file-preview chunks with LibreDWG's independent thumbnail chain."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

HASHES = {
    "AC1021": "70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a",
    "AC1024": "53ecc28e54ff0bbfb022989c47fd1cb16eb07a98825309b66cdf316d900fe4ce",
    "AC1027": "4c63508dd794d5cdfb56c60aded47928999b02619ea8c2ef435a4b74e60d24d6",
    "AC1032": "0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528",
}


def compare(reader, dwgread, path, expected_hash):
    source = path.read_bytes()
    if hashlib.sha256(source).hexdigest() != expected_hash:
        raise ValueError(f"unexpected witness hash: {path}")
    position = struct.unpack_from("<I", source, 13)[0]
    oracle = subprocess.run([dwgread, "-O", "JSON", str(path)], check=True,
                            capture_output=True, text=True)
    chain = bytes.fromhex(json.loads(oracle.stdout)["THUMBNAILIMAGE"]["chain"])
    if len(chain) != 20 + struct.unpack_from("<I", chain)[0] or chain[-16:] != bytes.fromhex(
            "E0DA92F82BC9D7D762A835C062BBEFD4"):
        raise ValueError("unexpected LibreDWG preview chain length")
    count = chain[4]
    expected = []
    for index in range(count):
        code, start, size = struct.unpack_from("<BII", chain, 5 + 9 * index)
        relative = start - (position + 16)
        if relative < 0 or relative + size > len(chain) - 16:
            raise ValueError("LibreDWG preview directory exceeds chain")
        expected.append((code, chain[relative:relative + size]))
    native = subprocess.check_output([reader, "--dump", str(path)], text=True)
    actual = []
    for line in native.splitlines():
        code, data = line.split(" ", 1)
        actual.append((int(code), bytes.fromhex(data)))
    if not expected or actual != expected:
        raise ValueError(f"preview chunks differ: {path}")
    return [(code, len(data)) for code, data in actual]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    for version, digest in HASHES.items():
        chunks = compare(args.reader, args.dwgread, args.directory / (version + ".dwg"), digest)
        print(version, chunks)


if __name__ == "__main__":
    main()
