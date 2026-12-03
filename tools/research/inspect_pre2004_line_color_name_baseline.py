#!/usr/bin/env python3
"""Independently inspect generated pre-fix LINE color-name outputs.

This historical baseline is not a producer or native-rendering witness.
"""
import argparse
import hashlib
import json
from pathlib import Path

import ezdxf


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    args = parser.parse_args()
    records = []
    for number, version in ((10, 'AC1009'), (12, 'AC1014'), (13, 'AC1015'), (14, 'AC1018')):
        for binary in (False, True):
            for lossless in (False, True):
                path = args.directory / (str(number) + ('-binary' if binary else '-ascii')
                                         + ('-lossless.dxf' if lossless else '-compatible.dxf'))
                raw = path.read_bytes()
                if version.encode() not in raw:
                    raise ValueError(f'missing physical version marker: {path}')
                signature = b'AutoCAD Binary DXF\r\n\x1a\x00'
                if raw.startswith(signature) != binary:
                    raise ValueError(f'wrong physical encoding: {path}')
                doc = ezdxf.readfile(path)
                lines = list(doc.modelspace().query('LINE'))
                if len(lines) != 1:
                    raise ValueError(f'expected one LINE: {path}')
                line = lines[0]
                name = line.dxf.get('color_name', None)
                expected = 'Palette$Blue' if version == 'AC1018' else None
                if name != expected or tuple(line.dxf.start) != (1., 2., 3.) or tuple(line.dxf.end) != (4., 5., 6.) or line.dxf.color != 256:
                    raise ValueError(f'LINE baseline differs: {path}, name={name!r}')
                records.append({'path': str(path), 'physicalVersion': version,
                                'peerVersion': doc.dxfversion, 'binary': binary,
                                'textPolicy': 'RequireLossless' if lossless else 'Compatible',
                                'sha256': hashlib.sha256(raw).hexdigest(), 'colorName': name})
    print(json.dumps({'schema':'generated-line-color-name-baseline-v1',
                      'ezdxfVersion':ezdxf.__version__, 'outputs':records,
                      'limits':['Generated direct writer only; not native producer or rendering evidence.',
                                'ezdxf upgrades AC1014 to AC1015 in memory; physical marker is checked separately.']}, indent=2))


if __name__ == '__main__':
    main()
