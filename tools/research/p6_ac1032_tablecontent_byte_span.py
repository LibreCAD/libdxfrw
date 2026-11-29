#!/usr/bin/env python3
"""Verify two observed AC1032 TABLECONTENT value spans in a scratch frame.

The source and frame hashes bind this check to the documented GeometryHelper
pair and to the pinned dwg-rs extraction. This verifies selected physical bits,
not handle semantics, native API state, or authority over the ODA specification.
"""
import argparse
import hashlib
import json
from pathlib import Path

SOURCE_HASH = "348b4f0a33c4d97d1a78a695b189a0a6223a43fd64c0615f3b7a5e967c9224c8"
FRAME_HASH = "6540feb716bfe1052662d0682220d18242c4b9749edb40e722f50f26a7ae2b65"
STRING_STREAM_START = 1796
SPANS = ((550, 640, "Head"), (1412, 1454, "x"))


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def check(frame):
    def bits(start, count):
        if start < 0 or count < 0 or start + count > len(frame) * 8:
            raise ValueError("bit range outside frame")
        value = 0
        for bit in range(start, start + count):
            value = (value << 1) | ((frame[bit // 8] >> (7 - bit % 8)) & 1)
        return value

    found = []
    for start, end, expected in SPANS:
        # Selected preceding BL flags/type are each 01 + one byte; the next
        # BL unit has the compact zero selector 10.
        if (bits(start - 20, 2) != 1 or bits(start - 18, 8) != 6
                or bits(start - 10, 2) != 1 or bits(start - 8, 8) != 4
                or bits(end, 2) != 2):
            raise ValueError("candidate flags, type or unit mismatch")
        # The candidate BL byte count has a two-bit 01 prefix and one byte.
        if bits(start, 2) != 1:
            raise ValueError("unexpected BL selector")
        count = bits(start + 2, 8)
        if start + 10 + count * 8 != end or end > STRING_STREAM_START:
            raise ValueError("candidate payload boundary mismatch")
        raw = bytes(bits(start + 10 + i * 8, 8) for i in range(count))
        if raw.decode("utf-16le") != expected + "\0":
            raise ValueError("candidate string mismatch")
        found.append({"flagsStartBit": start - 20, "flags": 6, "type": 4,
                      "startBit": start, "endBit": end, "unit": 0, "payloadBytes": count,
                      "payloadHex": raw.hex(), "text": expected})
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("frame", type=Path)
    args = parser.parse_args()
    source, frame = args.source.read_bytes(), args.frame.read_bytes()
    if sha256(source) != SOURCE_HASH or sha256(frame) != FRAME_HASH:
        raise ValueError("source or extracted frame hash mismatch")
    spans = check(frame)
    for bit in (SPANS[0][0] - 18, SPANS[0][0] + 10, SPANS[0][1]):
        damaged = bytearray(frame)
        damaged[bit // 8] ^= 1 << (7 - bit % 8)
        try:
            check(damaged)
        except (ValueError, UnicodeDecodeError):
            pass
        else:
            raise ValueError("damaged candidate was accepted")
    if check(frame) != spans:
        raise ValueError("corrected same-input retry changed")
    print(json.dumps({"ok": True, "sourceSha256": SOURCE_HASH, "frameSha256": FRAME_HASH,
                      "stringStreamStartBit": STRING_STREAM_START, "spans": spans,
                      "negativeAndRetry": "passed"}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
