#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate and independently verify ODA tilted-plane MLINE DWG controls."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile


def author(source, destination):
    lines = source.read_text(encoding='utf-8').splitlines()
    if len(lines) % 2:
        raise ValueError('odd group/value count')
    pairs = [(int(lines[i]), lines[i + 1]) for i in range(0, len(lines), 2)]

    def locate(sequence, start=0):
        matches = [i for i in range(start, len(pairs) - len(sequence) + 1)
                   if pairs[i:i+len(sequence)] == sequence]
        if len(matches) != 1:
            raise ValueError(f'expected unique {sequence}, got {len(matches)}')
        return matches[0]

    seed = locate([(9, '$HANDSEED')])
    if pairs[seed + 1][0] != 5:
        raise ValueError('missing handle seed')
    pairs[seed + 1] = (5, '46')
    t = 1 / math.sqrt(29)
    dx, dz = 5 * t, 2 * t
    mline = [(0,'MLINE'),(5,'42'),(330,'1'),(100,'AcDbEntity'),(8,'0'),
             (100,'AcDbMline'),(2,'Standard'),(340,'41'),(40,'1.0'),
             (70,'0'),(71,'1'),(72,'3'),(73,'2'),(10,'0'),(20,'0'),(30,'0'),
             (210,'0'),(220,'1'),(230,'0')]
    vertices = [((0, 0, 0), (dx, 0, dz), (dz, 0, -dx), -1.0),
                ((10, 0, 4), (dx, 0, -dz), (0, 0, -1), -math.sqrt(29)/5),
                ((15, 0, 2), (dx, 0, -dz), (-dz, 0, -dx), -1.0)]
    for point, direction, miter, lower in vertices:
        for code, values in ((11, point), (12, direction), (13, miter)):
            mline.extend((code + i*10, repr(float(value))) for i,value in enumerate(values))
        mline.extend([(74,'2'),(41,'0'),(41,'0'),(75,'0'),
                      (74,'2'),(41,repr(lower)),(41,'0'),(75,'0')])
    line = [(0,'LINE'),(5,'43'),(330,'1'),(100,'AcDbEntity'),(8,'0'),
            (100,'AcDbLine'),(10,'30'),(20,'0'),(30,'0'),(11,'40'),(21,'0'),(31,'0')]
    ent = locate([(0,'SECTION'),(2,'ENTITIES')])
    end = next(i for i in range(ent+2,len(pairs)) if pairs[i] == (0,'ENDSEC'))
    pairs[ent+2:end] = mline + line
    eof = locate([(0,'EOF')])
    objects = [(0,'SECTION'),(2,'OBJECTS'),
      (0,'DICTIONARY'),(5,'45'),(330,'0'),(100,'AcDbDictionary'),(281,'1'),
      (3,'ACAD_MLINESTYLE'),(350,'44'),
      (0,'DICTIONARY'),(5,'44'),(330,'45'),(100,'AcDbDictionary'),(281,'1'),
      (3,'Standard'),(350,'41'),
      (0,'MLINESTYLE'),(5,'41'),(330,'44'),(100,'AcDbMlineStyle'),(2,'Standard'),
      (70,'0'),(3,''),(62,'256'),(51,'90.0'),(52,'90.0'),(71,'2'),
      (49,'0.5'),(62,'256'),(6,'BYLAYER'),(49,'-0.5'),(62,'256'),(6,'BYLAYER'),
      (0,'ENDSEC')]
    pairs[eof:eof] = objects
    with destination.open('w',encoding='utf-8',newline='\n') as f:
        f.write(''.join(f'{code:3d}\n{value}\n' for code,value in pairs))



def verify(path, expected_version):
    data = json.loads(path.read_text(encoding='utf-8'))
    if data['FILEHEADER']['version'] != expected_version:
        raise ValueError('wrong DWG version')
    rows = data['OBJECTS']

    def one(predicate):
        result = [row for row in rows if predicate(row)]
        if len(result) != 1:
            raise ValueError('missing or duplicate selected object')
        return result[0]

    def object_with_handle(handle):
        return one(lambda row: isinstance(row.get('handle'), list)
                   and row['handle'][-1] == handle)

    def token(reference, role, value):
        return (isinstance(reference, list) and len(reference) >= 3
                and reference[0] == role and reference[-1] == value)

    def vector(actual, wanted):
        return len(actual) == len(wanted) and all(
            math.isclose(a, b, rel_tol=1e-11, abs_tol=1e-11)
            for a, b in zip(actual, wanted))

    mline, style, line, dictionary, root = (
        object_with_handle(x) for x in (0x42, 0x41, 0x43, 0x44, 0x45))
    if (mline.get('entity') != 'MLINE' or mline.get('entmode') != 2
            or not token(mline.get('mlinestyle'), 5, 0x41)
            or not vector(mline['base_point'], (0, 0, 0))
            or not vector(mline['extrusion'], (0, 1, 0))
            or style.get('object') != 'MLINESTYLE'
            or style.get('name', '').upper() != 'STANDARD'
            or not token(style.get('ownerhandle'), 4, 0x44)
            or dictionary.get('object') != 'DICTIONARY'
            or not token(dictionary.get('ownerhandle'), 4, 0x45)
            or not token(dictionary.get('items', {}).get('Standard'), 2, 0x41)
            or root.get('object') != 'DICTIONARY'
            or not token(root.get('items', {}).get('ACAD_MLINESTYLE'), 2, 0x44)
            or line.get('entity') != 'LINE' or line.get('entmode') != 2):
        raise ValueError('MLINE style / dictionary / entity graph mismatch')
    model = one(lambda row: row.get('object') == 'BLOCK_HEADER'
                and row.get('name') == '*Model_Space')
    members = [ref[-1] for ref in model['entities']]
    if members.count(0x42) != 1 or members.count(0x43) != 1:
        raise ValueError('modelspace membership mismatch')
    if len(style['lines']) != 2 or not vector([x['offset'] for x in style['lines']], (0.5, -0.5)):
        raise ValueError('MLINESTYLE element offsets mismatch')
    t = 1 / math.sqrt(29)
    dx, dz = 5*t, 2*t
    expected = [((0,0,0),(dx,0,dz),(dz,0,-dx),-1),
                ((10,0,4),(dx,0,-dz),(0,0,-1),-math.sqrt(29)/5),
                ((15,0,2),(dx,0,-dz),(-dz,0,-dx),-1)]
    if len(mline['verts']) != len(expected):
        raise ValueError('wrong MLINE vertex count')
    for actual, (position, direction, miter, lower) in zip(mline['verts'], expected):
        if (not vector(actual['vertex'], position)
                or not vector(actual['vertex_direction'], direction)
                or not vector(actual['miter_direction'], miter)
                or len(actual['lines']) != 2
                or not vector(actual['lines'][0]['segparms'], (0, 0))
                or not vector(actual['lines'][1]['segparms'], (lower, 0))
                or any(element['areafillparms'] for element in actual['lines'])):
            raise ValueError('MLINE vertex, direction, miter or parameters mismatch')
    print(f'{expected_version}: role-5 MLINESTYLE edge, source graph, tilted vertices and all parameters verified')



def checked(command):
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=180, check=False)
    if result.returncode:
        raise RuntimeError(f'command failed ({result.returncode}): {command}\n{result.stdout}')
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--oda', required=True)
    parser.add_argument('--dwgread', required=True)
    parser.add_argument('--probe', required=True)
    parser.add_argument('--workdir', type=Path, required=True)
    args = parser.parse_args()
    args.workdir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='tilted-mline-', dir=args.workdir) as temporary:
        root = Path(temporary)
        source = root / 'input'
        source.mkdir()
        dxf = source / 'tilted.dxf'
        author(args.source, dxf)
        for version, target in (('AC1018','ACAD2004'), ('AC1021','ACAD2007'), ('AC1024','ACAD2010')):
            output = root / version
            output.mkdir()
            checked([args.oda, str(source), str(output), target, 'DWG', '0', '1', '*.dxf'])
            dwg, observed = output / 'tilted.dwg', output / 'tilted.json'
            checked([args.dwgread, '-O', 'JSON', '-o', str(observed), str(dwg)])
            verify(observed, version)
            print(checked([args.probe, str(dwg), version]).strip())
            for name, artifact in (('source-dxf', dxf), ('oda-dwg', dwg), ('libredwg-json', observed)):
                print(f'{version} {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
