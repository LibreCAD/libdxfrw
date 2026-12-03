#!/usr/bin/env python3
"""Independently inspect successful generated LINE correction and R2004 output."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader


def physical_header_version(raw, binary):
    tags = list(binary_tags_loader(raw) if binary else
                ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
    headers = [i for i, tag in enumerate(tags[:-1])
               if tag.code == 0 and tag.value == 'SECTION'
               and tags[i + 1].code == 2 and tags[i + 1].value == 'HEADER']
    if len(headers) != 1:
        raise ValueError(f'expected one HEADER section, got {len(headers)}')
    start = headers[0] + 2
    end = next((i for i in range(start, len(tags))
                if tags[i].code == 0 and tags[i].value == 'ENDSEC'), None)
    if end is None:
        raise ValueError('HEADER section has no ENDSEC')
    values = [tags[i + 1].value for i in range(start, end - 1)
              if tags[i].code == 9 and tags[i].value == '$ACADVER'
              and tags[i + 1].code == 1]
    if len(values) != 1:
        raise ValueError(f'expected one HEADER $ACADVER value, got {len(values)}')
    return values[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    args = parser.parse_args()
    selected = sorted(p for p in args.directory.glob('*.dxf')
                      if p.name.startswith(('direct-', 'adapter-'))
                      and (p.name.endswith('-corrected.dxf') or p.name.endswith('-r2004.dxf')))
    if len(selected) != 96:
        raise ValueError(f'expected 96 corrected/modern files, got {len(selected)}')
    records = []
    for path in selected:
        raw = path.read_bytes()
        revision = next((v for name, v in (('-r12-', 'AC1009'), ('-r14-', 'AC1014'),
                                            ('-r2000-', 'AC1015'), ('-r2004.', 'AC1018'))
                         if name in path.name), None)
        binary = '-binary-' in path.name
        if raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00') != binary:
            raise ValueError(f'physical encoding mismatch: {path}')
        if revision is None or physical_header_version(raw, binary) != revision:
            raise ValueError(f'physical HEADER $ACADVER mismatch: {path}')
        doc = ezdxf.readfile(path)
        lines = list(doc.modelspace().query('LINE'))
        if len(lines) != 1:
            raise ValueError(f'expected one LINE: {path}')
        line = lines[0]
        name = line.dxf.get('color_name', None)
        expected = 'Palette$Blue' if revision == 'AC1018' else None
        if (name != expected or line.dxf.color != 3 or line.dxf.get('true_color', None) is not None
                or tuple(line.dxf.start) != (1., 2., 3.) or tuple(line.dxf.end) != (4., 5., 6.)):
            raise ValueError(f'LINE value mismatch: {path}, color name {name!r}')
        records.append({'file': path.name, 'sha256': hashlib.sha256(raw).hexdigest(),
                        'physicalVersion': revision, 'peerVersion': doc.dxfversion,
                        'colorName': name})
    print(json.dumps({'schema': 'generated-pre2004-line-color-name-refusal-v1',
                      'ezdxfVersion': ezdxf.__version__, 'outputCount': len(records),
                      'outputs': records,
                      'limits': ['Generated outputs only; no native producer/rendering evidence.',
                                 'ezdxf upgrades AC1014 to AC1015 in memory; physical HEADER $ACADVER is checked separately.']}, indent=2))


if __name__ == '__main__':
    main()
