#!/usr/bin/env python3
"""Audit one public Autodesk AC1024 sample's decompressed LTYPE spans.

Inputs are caller-provided external data; no drawing or section is shipped.
Use the separately documented section probes to produce the two section inputs.
This byte walk is independent of the decoder that extracted the sections.
"""
import argparse
import hashlib
import json
from pathlib import Path


def sha(data):
    return hashlib.sha256(data).hexdigest()


def crc16(data):
    crc = 0xC0C1
    for value in data:
        crc ^= value
        for _ in range(8):
            crc = (crc >> 1) ^ (0xA001 if crc & 1 else 0)
    return crc


def bits(data):
    return ''.join(f'{value:08b}' for value in data)


def verify_record(data, start, body_len):
    end = start + 3 + body_len
    if end + 2 > len(data):
        raise ValueError('truncated object record')
    actual = crc16(data[start:end])
    if actual != int.from_bytes(data[end:end + 2], 'little'):
        raise ValueError('object CRC mismatch')
    return data[start + 3:end], actual


def name_at(body):
    raw = bits(body)
    if raw[51:53] != '01':
        raise ValueError('unexpected TU length tag')
    units = int(raw[53:61], 2)
    if units != 7:
        raise ValueError('unexpected TU length')
    codepoints = []
    for offset in range(61, 61 + units * 16, 16):
        lo = int(raw[offset:offset + 8], 2)
        hi = int(raw[offset + 8:offset + 16], 2)
        codepoints.append(lo | (hi << 8))
    return b''.join(value.to_bytes(2, 'little') for value in codepoints).decode('utf-16le')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dwg', type=Path)
    parser.add_argument('objects', type=Path)
    parser.add_argument('header', type=Path)
    args = parser.parse_args()
    source, objects, header = (path.read_bytes() for path in (args.dwg, args.objects, args.header))
    expected = (
        '854c8ebed8726add72ba4a9a2a19ba0d010372f5cadefb40e648cdf881cad858',
        '13a9998e17af91901d60440811d98d8ce464b215223eb22406d7692202b5e767',
        'f7eee2c56a1c2e25e85b7b6db8ca77dab362064672492604b3c01b5500c113b8')
    if tuple(map(sha, (source, objects, header))) != expected or source[:6] != b'AC1024':
        raise ValueError('source or extracted-section identity mismatch')
    body, control_crc = verify_record(objects, 218, 16)
    raw = bits(body)
    control = [raw[a:b] for a, b in ((42, 50), (50, 66), (66, 90), (90, 106), (106, 122), (122, 128))]
    if control != ['01000000', '0010000100010110', '001000100000000110110001',
                   '0011000100010100', '0011000100010101', '111111']:
        raise ValueError('LTYPE_CONTROL handle stream mismatch')
    names = []
    for pos in (12692, 12724):
        record, _ = verify_record(objects, pos, 27)
        names.append(name_at(record))
    if names != ['ByBlock', 'ByLayer']:
        raise ValueError('target LTYPE names mismatch')
    header_tokens = [header[pos:pos + 2].hex() for pos in (840, 842, 844)]
    if header_tokens != ['5115', '5114', '5116']:
        raise ValueError('LTYPE HEADER tokens mismatch')
    print(json.dumps({'sourceSha256': sha(source), 'objectsSha256': sha(objects),
                      'headerSha256': sha(header), 'controlCrc16': f'{control_crc:04X}',
                      'specialHandles': ['0x14', '0x15'], 'targetNames': names,
                      'headerTokens': header_tokens, 'bitRangeConvention': '[start,end)'}, indent=2))


if __name__ == '__main__':
    main()
