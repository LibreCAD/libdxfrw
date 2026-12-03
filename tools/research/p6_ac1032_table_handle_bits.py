#!/usr/bin/env python3
"""Check selected handle bits in peer-extracted, hash-bound AC1032 frames.

Offsets are peer-derived; these checks do not establish complete framing,
native semantics, or output eligibility. Frames stay outside the repository.
"""
import argparse
import hashlib
from pathlib import Path

SOURCE = "348b4f0a33c4d97d1a78a695b189a0a6223a43fd64c0615f3b7a5e967c9224c8"
CASES = {
    "9B": ("6540feb716bfe1052662d0682220d18242c4b9749edb40e722f50f26a7ae2b65", 6285, bytes.fromhex("a1 03")),
    "9C": ("5333c15f71404954d021fe11286299a1c8e96c31fa39ee8941b4569c10ca4592", 2307, bytes.fromhex("a1 02")),
    "9D": ("cc6043b2347e163972709d4172b3f956cc736dd177a2e069f608d77ae572e871", 399, bytes.fromhex("c1 21 21 9e")),
    "9E": ("a18d61b0795737c78cdc5b15e52dc8a77fde19fc62286b7532b55134fbb81da4", 1157, bytes.fromhex("80 41 9d")),
}


def bits(data, start, count):
    if start < 0 or start + count * 8 > len(data) * 8:
        raise ValueError("frame truncated")
    return bytes(sum(((data[(start + 8*i + j)//8] >> (7-(start + 8*i + j)%8)) & 1) << (7-j)
                     for j in range(8)) for i in range(count))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("frames", type=Path, help="directory with p6-gh2021-frame-<handle>.bin")
    a = p.parse_args()
    if hashlib.sha256(a.source.read_bytes()).hexdigest() != SOURCE:
        raise ValueError("source hash mismatch")
    for handle, (digest, start, expected) in CASES.items():
        raw = (a.frames / ("p6-gh2021-frame-" + handle + ".bin")).read_bytes()
        if hashlib.sha256(raw).hexdigest() != digest or bits(raw, start, len(expected)) != expected:
            raise ValueError("frame hash or handle bits mismatch: " + handle)
        changed = bytearray(raw)
        changed[start//8] ^= 1 << (7-start%8)
        if bits(changed, start, len(expected)) == expected or bits(raw, start, len(expected)) != expected:
            raise ValueError("mutation or retry failed: " + handle)
        print(f"{handle} bit={start} bytes={expected.hex()} mutation=refused retry=pass")
    print("PASS: selected peer-derived handle spans; full framing and semantics remain unqualified")


if __name__ == "__main__":
    main()
