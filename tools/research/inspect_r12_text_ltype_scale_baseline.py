#!/usr/bin/env python3
"""Observe generated TEXT linetype scale and physical DXF version tags."""
import hashlib
import io
import json
import sys
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader


def physical_header_version(tags):
    headers = [i for i in range(len(tags)-1) if tags[i].code == 0 and tags[i].value == 'SECTION'
               and tags[i+1].code == 2 and tags[i+1].value == 'HEADER']
    if len(headers) != 1:
        raise ValueError('expected exactly one physical HEADER section')
    start = headers[0] + 2
    end = next((i for i in range(start,len(tags)) if tags[i].code == 0 and tags[i].value == 'ENDSEC'), None)
    if end is None:
        raise ValueError('physical HEADER has no ENDSEC')
    versions = [i for i in range(start,end) if tags[i].code == 9 and tags[i].value == '$ACADVER']
    if len(versions) != 1 or versions[0]+1 >= end or tags[versions[0]+1].code != 1:
        raise ValueError('expected exactly one physical HEADER $ACADVER/group-1 pair')
    return tags[versions[0]+1].value


def observe(path):
    raw = path.read_bytes()
    binary = raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')
    tags = list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf8'))))
    header = physical_header_version(tags)
    starts = [i for i, tag in enumerate(tags) if tag.code == 0 and tag.value == 'TEXT']
    if len(starts) != 1:
        raise ValueError('expected one physical TEXT record')
    start = starts[0]
    end = next(i for i in range(start + 1, len(tags)) if tags[i].code == 0)
    scales = [float(tag.value) for tag in tags[start:end] if tag.code == 48]
    doc = ezdxf.readfile(path)
    lines = list(doc.modelspace().query('TEXT'))
    if len(lines) != 1:
        raise ValueError('expected one peer TEXT record')
    text = lines[0]
    return {'path': str(path), 'sha256': hashlib.sha256(raw).hexdigest(),
            'binary': binary, 'physicalHeaderVersion': header, 'peerVersion': doc.dxfversion,
            'physicalGroup48': scales, 'peerScale': text.dxf.get('ltscale', 1.0),
            'peerInvisible': text.dxf.get('invisible', 0), 'peerText': text.dxf.text,
            'peerInsertion': list(text.dxf.insert), 'peerHeight': text.dxf.height}



def self_test_header():
    from types import SimpleNamespace
    def tag(code,value):
        return SimpleNamespace(code=code,value=value)
    valid=[tag(0,'SECTION'),tag(2,'HEADER'),tag(9,'$ACADVER'),tag(1,'AC1014'),tag(0,'ENDSEC')]
    if physical_header_version([tag(9,'$ACADVER'),tag(1,'WRONG')]+valid) != 'AC1014':
        raise ValueError('version outside HEADER changed the result')
    invalid=([tag(9,'$ACADVER'),tag(1,'AC1014')],valid[:-1],
             valid[:4]+[tag(9,'$ACADVER'),tag(1,'AC1015')]+valid[4:],
             valid[:4]+[tag(9,'$ACADVER'),tag(2,'WRONG')]+valid[4:])
    for candidate in invalid:
        try:
            physical_header_version(candidate)
        except ValueError:
            continue
        raise ValueError('invalid HEADER accepted')
    print('PASS: physical HEADER boundary and duplicate controls')


def main():
    if sys.argv[1:] == ['--self-test-header']:
        self_test_header()
        return
    if len(sys.argv) != 6:
        raise SystemExit('expected source, R12 ASCII, R12 binary, R14 ASCII, R14 binary')
    results = [observe(Path(name)) for name in sys.argv[1:]]
    expected = [('AC1015',False,[2.5],2.5),('AC1009',False,[],1.0),('AC1009',True,[],1.0),
                ('AC1014',False,[2.5],2.5),('AC1014',True,[2.5],2.5)]
    for result, (version,binary,scales,scale) in zip(results,expected):
        if (result['physicalHeaderVersion'],result['binary'],result['physicalGroup48'],result['peerScale']) != (version,binary,scales,scale):
            raise ValueError('mismatched physical header, group 48 or peer scale: '+str(result))
        if result['peerInvisible'] != 0 or result['peerText'] != 'HIDDEN' or result['peerInsertion'] != [1,2,0] or result['peerHeight'] != 2.5:
            raise ValueError('selected peer TEXT values differ: '+str(result))
    print(json.dumps({'ezdxfVersion':ezdxf.__version__, 'results':results},indent=2))

if __name__ == '__main__':
    main()
