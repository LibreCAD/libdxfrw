#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare selected fields on externally supplied Apache Tika DWG witnesses."""
import argparse
import hashlib
import importlib
import json
from pathlib import Path
import subprocess

from dwg_dictionary_reference import JsonObject
import dwg_text_witness


# Counts are in KINDS order; a zero is an observed absence, not qualification.
KINDS = ('layout', 'mlinestyle', 'plotsettings', 'dictionary', 'dictionaryvar',
         'scale', 'sortents', 'xrecord')
WITNESSES = {
    'testDWG2010.dwg': ('887781c9e0e151cb9d22738913bcfc35ee13f552c69c0a6c53de7311583dfe2d',
                       b'AC1024', (3, 1, 0, (31, 0), 9, 33, 0, (4, 0, 8))),
    'testDWG-AC1027.dwg': ('c63d82327430e6759d8e6930e5b457afb76538ce3311a2abd15ba12726ac277b',
                           b'AC1027', (2, 1, 1, (162, 0), 10, 34, 2, (5169, 0, 14080))),
    'testDWG-AC1032.dwg': ('2de8f0e86939df1c4c77422deecd474fd958efcf9619554a1bdf83157f9176b2',
                           b'AC1032', (2, 1, 6, (37, 0), 12, 14, 1, (10, 0, 607))),
}
TEXT_COUNTS = {
    'testDWG2010.dwg': {'T': 0, 'M': 7},
    'testDWG-AC1027.dwg': {'T': 20, 'M': 2},
    'testDWG-AC1032.dwg': {'T': 0, 'M': 0},
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--probe-dir', required=True, type=Path)
    parser.add_argument('--dwgread', required=True)
    parser.add_argument('--dir', required=True, type=Path)
    args = parser.parse_args()
    modules = [importlib.import_module('dwg_' + kind + '_reference') for kind in KINDS]
    for mod in modules:
        mod.check_comparator()
    for name, (digest, version, counts) in WITNESSES.items():
        path = args.dir / name
        data = path.read_bytes()
        if data[:6] != version or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f'{path}: witness identity differs')
        result = subprocess.run([args.dwgread, '-O', 'minJSON', str(path)],
                                check=True, capture_output=True, timeout=90)
        objects = json.loads(result.stdout, object_pairs_hook=JsonObject)['OBJECTS']
        for kind, mod, expected in zip(KINDS, modules, counts):
            probe = str(args.probe_dir / ('libdxfrw_dwg_' + kind + '_oracle_dump'))
            if hasattr(mod, 'capture'):
                count = mod.compare(mod.capture(probe, path), mod.reference(objects), path)
            else:
                count = mod.compare(mod.read_probe(probe, path), objects)
            if count != expected:
                raise ValueError(f'{path}: {kind}: {count!r} != {expected!r}')
            print(f'{name}: {kind}: {count}', flush=True)
        reader = str(args.probe_dir / 'libdxfrw_dwg_basic_geometry_witness')
        actual = dwg_text_witness.native(reader, path)
        expected = dwg_text_witness.libredwg(args.dwgread, path)
        dwg_text_witness.compare(actual, expected, path, TEXT_COUNTS[name])
        print(f'{name}: TEXT/MTEXT: {TEXT_COUNTS[name]}', flush=True)


if __name__ == '__main__':
    main()
