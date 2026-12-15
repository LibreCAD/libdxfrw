#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare publisher-declared AutoCAD 2016 geometry with LibreDWG."""
import argparse
import hashlib
import json
from pathlib import Path

import dwg_basic_geometry_witness as geometry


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
    if (not geometry.equal_fields([1, 2, 3], [1, 2, 3])
            or geometry.equal_fields([1, 2], [1, 2, 3])
            or geometry.equal_fields([1, 4, 3], [1, 2, 3])):
        raise ValueError('geometry comparator control failed')
    for row in rows + manifest_data['polylines']:
        path = args.dir / row['file']
        data = path.read_bytes()
        if (data[:6].decode('ascii') != row['version']
                or hashlib.sha256(data).hexdigest() != row['sha256']):
            raise ValueError(f'{path}: witness identity differs')
        if row['kind'] == 'W':
            geometry.compare_polyline(args.reader, args.dwgread, path)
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
