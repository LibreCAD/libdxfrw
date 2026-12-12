#!/usr/bin/env python3
"""Swap two LTYPE_CONTROL reference tokens in a selected local AC1024 DWG.

This creates a deliberately modified scratch drawing for refusal/retry tests.
It is limited to the known uncompressed generated profile and never edits the
source. A checksum-valid mutation is not an independent producer witness.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from mutate_ac1027_default_graph_crc import crc16, find_page, require, reseal

EXPECTED_FRAME = bytes.fromhex('0e00460e00416880900c08444c440c43c00d9c')


def generate(source, digest, destination):
    raw = source.read_bytes()
    require(hashlib.sha256(raw).hexdigest() == digest, 'source SHA-256 mismatch')
    require(raw[:6] == b'AC1024', 'not AC1024')
    page, header, size = find_page(raw, 2)
    frame = page + 32 + 4
    require(size >= 4 + len(EXPECTED_FRAME), 'control frame outside page')
    require(raw[frame:frame + len(EXPECTED_FRAME)] == EXPECTED_FRAME,
            'not the selected generated control frame')
    crc_at = frame + len(EXPECTED_FRAME) - 2
    require(crc16(raw[frame:crc_at]) == struct.unpack_from('<H', raw, crc_at)[0],
            'source frame CRC mismatch')
    data = bytearray(raw)
    body_at = frame + 3
    bits = ''.join(f'{b:08b}' for b in data[body_at:crc_at])
    require(bits[74:90] == '0011000100010000'
            and bits[90:106] == '0011000100001111', 'unexpected special tokens')
    bits = bits[:74] + bits[90:106] + bits[74:90] + bits[106:]
    data[body_at:crc_at] = bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))
    struct.pack_into('<H', data, crc_at, crc16(data[frame:crc_at]))
    reseal(data, page, header, size)
    find_page(data, 2)  # Recheck the outer page checksums after resealing.
    require(crc16(data[frame:crc_at]) == struct.unpack_from('<H', data, crc_at)[0],
            'mutated frame CRC mismatch')
    with destination.open('xb') as output:
        output.write(data)
    print(f'{destination} sha256={hashlib.sha256(data).hexdigest()}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--sha256', required=True)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    generate(args.source, args.sha256.lower(), args.output)


if __name__ == '__main__':
    main()
