#!/usr/bin/env python3
"""Independent bounded readback of generated POINT/CIRCLE/ARC baseline outputs."""
import hashlib
import io
import json
import sys
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader

if not __debug__:
    raise SystemExit("Run without Python optimization; checks require assertions")

root = Path(sys.argv[1])
rows = []
for kind, typename in enumerate(('POINT', 'CIRCLE', 'ARC')):
    for index, version in enumerate(('AC1009', 'AC1014', 'AC1015', 'AC1018')):
        for binary in (0, 1):
            for lossless in (0, 1):
                path = root / f'{kind}-{index}-{binary}-{lossless}.dxf'
                raw = path.read_bytes()
                assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00') == bool(binary)
                tags = list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
                starts = [i for i, tag in enumerate(tags[:-1]) if tag.code == 0 and tag.value == 'SECTION'
                          and tags[i+1].code == 2 and tags[i+1].value == 'HEADER']
                assert len(starts) == 1
                start = starts[0]+2
                end = next(i for i in range(start, len(tags)) if tags[i].code == 0 and tags[i].value == 'ENDSEC')
                actual = [tags[i+1].value for i in range(start,end-1) if tags[i].code == 9
                          and tags[i].value == '$ACADVER' and tags[i+1].code == 1]
                assert actual == [version]
                doc = ezdxf.readfile(path)
                objects = list(doc.modelspace());assert len(objects) == 1
                entity = objects[0];assert entity.dxftype() == typename
                assert tuple(entity.dxf.location if typename == 'POINT' else entity.dxf.center) == (1.,2.,0.)
                if typename != 'POINT': assert entity.dxf.radius == 2.
                assert entity.dxf.color == 3 and entity.dxf.get('true_color',None) is None
                name = entity.dxf.get('color_name',None)
                assert name == ('Palette$Blue' if version == 'AC1018' else None)
                rows.append({'file':path.name, 'sha256':hashlib.sha256(raw).hexdigest(),
                             'physicalVersion':version, 'peerVersion':doc.dxfversion, 'name':name})
print(json.dumps({'schema':'pre2004-primitive-color-name-baseline-v1', 'ezdxf':ezdxf.__version__,
                  'outputs':rows, 'limits':['Generated direct writers only; no native producer or renderer.',
                  'ezdxf upgrades physical AC1014 to AC1015 in memory; HEADER version is separately checked.']}, indent=2))
