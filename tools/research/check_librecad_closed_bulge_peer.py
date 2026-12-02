#!/usr/bin/env python3
"""Independently check selected LibreCAD closed-bulge DXF outputs; opt-in ezdxf 1.4.5."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import ezdxf

class CheckFailed(Exception):
    pass

def require(condition, message):
    if not condition:
        raise CheckFailed(message)

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def inspect(path, edit):
    require(not Path(path).read_bytes().startswith(b'AutoCAD Binary DXF'), 'physical encoding')
    d = ezdxf.readfile(path)
    require(d.dxfversion == 'AC1021', 'version')
    entities = list(d.modelspace())
    require(len(entities) == 1, 'entity count')
    e = entities[0]
    require(e.dxftype() == ('LWPOLYLINE' if edit == 0 else 'POLYLINE'), 'entity kind')
    if edit == 0:
        require(e.closed, 'closure')
        points = [(float(x), float(y), float(b)) for x, y, b in e.get_points('xyb')]
        expected = [(0., 0., .25), (10., 5., 0.), (5., 0., -.5)]
    else:
        require(e.is_closed, 'closure')
        points = [(float(v.dxf.location.x), float(v.dxf.location.y), float(v.dxf.bulge)) for v in e.vertices]
        expected = [(0., 0., -.5), (-5., 0., 0.), (-10., 5., .25)]
        require(e.vertices[0].has_xdata('LibreCad'), 'ellipse sidecar')
        tags = e.vertices[0].get_xdata('LibreCad')
        require([(t.code, float(t.value)) for t in tags] == [(1040, 3.125), (1041, 3.125)], 'ellipse sidecar values')
    require(len(points) == 3, 'vertex count')
    for a, b in zip(points, expected):
        require(all(abs(x-y) < 1.e-8 for x, y in zip(a, b)), 'vertex/bulge')
    audit = d.audit()
    require(not audit.errors and not audit.fixes, 'audit')
    return points

def check(path, edit, out):
    before = sha(path)
    points = inspect(path, edit)
    # A peer-saved, physically distinct file with only the selected closing
    # bulge altered in the decoded model must fail our semantic comparison.
    d = ezdxf.readfile(path)
    e = list(d.modelspace())[0]
    if edit == 0:
        rows = list(e.get_points('xyseb'))
        row = list(rows[-1]); row[-1] = 0.; rows[-1] = row
        e.set_points(rows, format='xyseb')
    else:
        e.vertices[-1].dxf.bulge = 0.
    negative = out / ('negative-' + Path(path).parent.name + '-' + str(edit) + '.dxf')
    d.saveas(negative)
    try:
        inspect(negative, edit)
    except CheckFailed as exc:
        require(str(exc) == 'vertex/bulge', 'negative failed for unrelated reason')
    else:
        raise CheckFailed('negative unexpectedly passed')
    require(sha(path) == before, 'input changed')
    inspect(path, edit)
    return {'path': str(path), 'sha256': before, 'points': points,
            'peerAuditErrors': 0, 'peerAuditFixes': 0,
            'negative': {'path': str(negative), 'sha256': sha(negative),
                         'changed': 'decoded closing bulge, peer-saved physical file',
                         'rejectedFor': 'vertex/bulge', 'freshOriginalRetry': 'PASS'}}

def main():
    p=argparse.ArgumentParser()
    for name in ('bundled-0','bundled-1','system-0','system-1','output'):
        p.add_argument('--'+name,required=True)
    args=p.parse_args()
    require(ezdxf.__version__ == '1.4.5', 'unexpected ezdxf version')
    out=Path(args.output).parent
    require(out.is_dir(), 'output directory missing')
    paths=[args.bundled_0,args.bundled_1,args.system_0,args.system_1]
    require(len({Path(path).resolve() for path in paths}) == 4, 'witness paths must be distinct')
    result={'peer':'ezdxf 1.4.5', 'files':[check(path, i%2, out) for i,path in enumerate(paths)],
            'limits':['consumer creates geometry in memory before editing; no input DXF import is asserted',
                      'negative is a peer-saved output after decoded edit, not a producer input or consumer refusal test',
                      'generated AC1021 ASCII DXF, headless; no native rendering or GUI claim']}
    for i in range(2):
        a=result['files'][i]['points']; b=result['files'][i+2]['points']
        require(all(abs(x-y)<1.e-8 for p,q in zip(a,b) for x,y in zip(p,q)), 'provider mismatch')
    Path(args.output).write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: four outputs, independent geometry/bulges/sidecar, audit, changed-bulge negatives and retries')

if __name__ == '__main__':
    try: main()
    except (CheckFailed, OSError, ValueError) as exc:
        print('FAIL:',exc,file=sys.stderr); sys.exit(1)
