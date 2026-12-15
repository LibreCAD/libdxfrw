#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare publisher-declared AutoCAD 2016 geometry with LibreDWG."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess

import dwg_basic_geometry_witness as geometry


def equal_fields(actual, expected):
    return len(actual) == len(expected) and all(
        math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9) for a, b in zip(actual, expected))


def compare_polyline(reader, dwgread, path):
    lines = subprocess.check_output([reader, str(path)], text=True, timeout=90).splitlines()
    rows = [line.split()[1:] for line in lines if line.startswith('W ')]
    objects = json.loads(subprocess.check_output(
        [dwgread, '-O', 'JSON', str(path)], stderr=subprocess.PIPE, timeout=90))['OBJECTS']
    reference = [obj for obj in objects if obj.get('entity') == 'LWPOLYLINE']
    if len(rows) != 1 or len(reference) != 1:
        raise ValueError(f'{path}: expected one LWPOLYLINE')
    obj = reference[0]
    # These producer samples have straight vertices and no per-vertex widths or IDs.
    if any(obj.get(key) for key in ('bulges', 'widths', 'vertexids')):
        raise ValueError(f'{path}: unreviewed vertex attributes')
    points = obj['points']
    expected = [obj['flag'], obj.get('elevation', 0), obj.get('thickness', 0),
                obj.get('const_width', 0), *obj.get('extrusion', (0, 0, 1)),
                len(points), len(points)]
    for x, y in points:
        expected.extend((x, y, 0, 0, 0, 0))
    actual = list(map(float, rows[0]))
    if not equal_fields(actual, expected):
        raise ValueError(f'{path}: LWPOLYLINE fields differ')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--reader', required=True)
    parser.add_argument('--dwgread', required=True)
    parser.add_argument('--dir', required=True, type=Path)
    args = parser.parse_args()
    manifest = Path(__file__).resolve().parents[1] / 'docs/research/pr106-nextgis-autocad2016-witness.json'
    manifest_data = json.loads(manifest.read_text())
    rows = manifest_data['records']
    if len(rows) != 36 or len(manifest_data['polylines']) != 6:
        raise ValueError('unexpected witness inventory size')
    if (not equal_fields([1, 2, 3], [1, 2, 3])
            or equal_fields([1, 2], [1, 2, 3])
            or equal_fields([1, 4, 3], [1, 2, 3])):
        raise ValueError('geometry comparator control failed')
    for row in rows + manifest_data['polylines']:
        path = args.dir / row['file']
        data = path.read_bytes()
        if (data[:6].decode('ascii') != row['version']
                or hashlib.sha256(data).hexdigest() != row['sha256']):
            raise ValueError(f'{path}: witness identity differs')
        if row['kind'] == 'W':
            compare_polyline(args.reader, args.dwgread, path)
            continue
        if row['kind'] not in geometry.COUNTS:
            raise ValueError(f'{path}: unknown geometry kind')
        counts = {kind: int(kind == row['kind']) for kind in geometry.COUNTS}
        actual = geometry.native_geometry(args.reader, path)
        reference = geometry.libredwg_geometry(args.dwgread, path)
        geometry.compare(actual, reference, path, counts)
    print(f'{len(rows)} geometry and {len(manifest_data["polylines"])} LWPOLYLINE records matched LibreDWG')


if __name__ == '__main__':
    main()
