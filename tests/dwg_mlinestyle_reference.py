#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned MLINESTYLE fields with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess

WITNESSES = {
    '9c40870a93a299f9d0ddbc1b35da363e1cf2dbed112d7413423643182eb97142': ('Pool_Detail.dwg', b'AC1021'),
    '7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1': ('blocks_and_tables_-_metric.dwg', b'AC1021'),
    '52d14a7bdb946099d3cf16fd276d19bd8924348fd02b2ddd0003cd4f6b34cce7': ('architectural_example-imperial.dwg', b'AC1024'),
    '3a6c23151ebec25320722f0ecaaf20a10073c60079d3616181395f1c73deee42': ('Cover.dwg', b'AC1027'),
}


def handle(value):
    return value[-1] if value else 0


def color(value):
    # These witnesses contain only canonical ByLayer CMC. Reject other encodings
    # until their independent mapping and physical source are reviewed.
    if value.get('rgb', '').lower() != 'c0000000':
        raise ValueError(f'unreviewed CMC {value!r}')
    return (256, -1, 192)


def element_linetype(element):
    # ODA 5.4.1 §20.4.73: BS index before R2018, hard pointer from R2018.
    # LibreDWG JSON may spell the nested field with a dot or underscore.
    indices = [key for key in ('lt.index', 'lt_index') if key in element]
    handles = [key for key in ('lt.ltype', 'lt_ltype') if key in element]
    if len(indices) == 1 and not handles:
        return element[indices[0]], 0
    if len(handles) == 1 and not indices:
        value = element[handles[0]]
        if (not isinstance(value, list) or len(value) != 4
                or value[0] not in (0, 5) or (value[0] == 0 and value[-1] != 0)):
            raise ValueError(f'unreviewed linetype handle {value!r}')
        return -1, handle(value)
    raise ValueError(f'ambiguous or missing linetype {element!r}')


def reference(objects):
    records = {}
    for obj in objects:
        if obj.get('object') != 'MLINESTYLE':
            continue
        key = handle(obj['handle'])
        if key in records:
            raise ValueError(f'duplicate oracle MLINESTYLE {key:x}')
        elements = tuple((e['offset'], *color(e['color']), *element_linetype(e))
                         for e in obj['lines'])
        records[key] = (handle(obj.get('ownerhandle')), obj['name'], obj['description'], obj['flag'],
                        *color(obj['fill_color']), math.degrees(obj['start_angle']),
                        math.degrees(obj['end_angle']), tuple(map(handle, obj.get('reactors', []))), elements)
    return records


def capture(probe, path):
    result = subprocess.run([probe, str(path)], check=True, capture_output=True, text=True, timeout=90)
    records = {}
    for line in result.stdout.splitlines():
        f = line.split('\t')
        if len(f) < 11:
            raise ValueError(f'{path}: short MLINESTYLE row')
        key = int(f[0]); n = int(f[10]); end = 11 + n
        if n < 0 or len(f) <= end or key in records:
            raise ValueError(f'{path}: malformed or duplicate MLINESTYLE')
        count = int(f[end]); values = f[end + 1:]
        if count < 0 or len(values) != 6 * count:
            raise ValueError(f'{path}: malformed MLINESTYLE elements')
        elements = tuple((float(values[i]), *map(int, values[i + 1:i + 6]))
                         for i in range(0, len(values), 6))
        records[key] = (int(f[1]), bytes.fromhex(f[2]).decode(), bytes.fromhex(f[3]).decode(),
                        *map(int, f[4:8]), *map(float, f[8:10]), tuple(map(int, f[11:end])), elements)
    return records


def equal(a, b):
    if isinstance(b, float):
        return isinstance(a, (int, float)) and math.isclose(a, b, rel_tol=1e-12, abs_tol=1e-12)
    if isinstance(b, tuple):
        return isinstance(a, tuple) and len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))
    return a == b


def compare(actual, expected, path):
    if actual.keys() != expected.keys():
        raise ValueError(f'{path}: MLINESTYLE identities differ')
    for key, row in expected.items():
        if not equal(actual[key], row):
            raise ValueError(f'{path}: MLINESTYLE {key:x}: {actual[key]!r} != {row!r}')
    return len(expected)


def check_comparator():
    if (element_linetype({'lt.index': 32767}) != (32767, 0)
            or element_linetype({'lt.ltype': [5, 1, 21, 21]}) != (-1, 21)
            or element_linetype({'lt_ltype': [5, 1, 21, 21]}) != (-1, 21)):
        raise ValueError('linetype control failed')
    for invalid in ({}, {'lt.index': 1, 'lt.ltype': [5, 1, 21, 21]},
                    {'lt.ltype': [5, 1, 21, 21], 'lt_ltype': [5, 1, 21, 21]},
                    {'lt.ltype': [4, 1, 21, 21]}, {'lt.ltype': [0, 1, 21, 21]}):
        try:
            element_linetype(invalid)
        except ValueError:
            continue
        raise ValueError('linetype control accepted invalid field')
    expected = {12: (4, 'Standard', 1.25, (3, 5))}
    if compare(expected, expected, 'control') != 1:
        raise ValueError('valid comparator control failed')
    for changed in ({13: expected[12]}, {12: (4, 'Other', 1.25, (3, 5))},
                    {12: (4, 'Standard', 2.5, (3, 5))}, {12: (4, 'Standard', 1.25, (5, 3))}):
        try:
            compare(changed, expected, 'control')
        except ValueError:
            continue
        raise ValueError('comparator accepted changed fields')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--probe'); parser.add_argument('--dwgread'); parser.add_argument('--dir', type=Path)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    check_comparator()
    if args.self_test:
        return
    if not (args.probe and args.dwgread and args.dir):
        parser.error('--probe, --dwgread and --dir are required')
    for digest, (name, version) in WITNESSES.items():
        path = args.dir / name
        data = path.read_bytes()
        if data[:6] != version or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f'{path}: witness identity differs')
        result = subprocess.run([args.dwgread, '-O', 'minJSON', str(path)], check=True,
                                capture_output=True, timeout=90)
        matched = compare(capture(args.probe, path), reference(json.loads(result.stdout)['OBJECTS']), path)
        if matched != 1:
            raise ValueError(f'{path}: expected one MLINESTYLE, got {matched}')
        print(f'{name}: {matched} matched')


if __name__ == '__main__':
    main()
