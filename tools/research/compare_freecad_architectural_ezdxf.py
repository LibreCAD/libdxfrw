#!/usr/bin/env python3
"""Compare the selected FreeCAD-handoff DXF with LibreDWG's source LINEs.

Requires ezdxf and the independently generated `dwgread -O JSON` source dump.
This peer check is separate from the FreeCAD import/edit/reopen assertions.
"""
import argparse
import hashlib
import json
from pathlib import Path

import ezdxf


def key(points):
    return tuple(sorted(tuple(round(float(v), 5) for v in point) for point in points))


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('source_json')
    parser.add_argument('handoff_dxf')
    args = parser.parse_args()
    data = json.loads(Path(args.source_json).read_text())
    lines = [item for item in data['OBJECTS'] if item.get('entity') == 'LINE' and item.get('entmode') == 2]
    source = {key([item['start'], item['end']]) for item in lines}
    doc = ezdxf.readfile(args.handoff_dxf)
    dxf_lines = list(doc.modelspace().query('LINE'))
    actual = {key([line.dxf.start, line.dxf.end]) for line in dxf_lines}
    assert len(lines) == len(source) == len(dxf_lines) == len(actual) == 22
    assert source == actual
    assert doc.header['$INSUNITS'] == 1
    print(json.dumps({'ezdxfVersion': ezdxf.__version__, 'sourceJsonSha256': sha(args.source_json),
                      'handoffDxfSha256': sha(args.handoff_dxf), 'modelspaceLinesMatched': len(source),
                      'insunits': doc.header['$INSUNITS'], 'status': 'PASS'}, indent=2))


if __name__ == '__main__':
    main()
