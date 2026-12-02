#!/usr/bin/env python3
"""Check physical tags and independent readback for generated primitive outputs."""
import hashlib
import io
import json
import math
import sys
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader

if sys.flags.optimize:
    raise RuntimeError('assertion checks require Python without -O')
root=Path(sys.argv[1]); result=[]
files=sorted(p for p in root.glob('*.dxf') if p.name.startswith(('direct-','adapter-'))
             and (p.name.endswith('-corrected.dxf') or p.name.endswith('-r2004.dxf')))
assert len(files)==256, len(files)
for path in files:
    parts=path.stem.split('-'); kind=int(parts[1]); binary=int(parts[3] if parts[0]=='direct' else parts[2])
    version={'r12':'AC1009','r14':'AC1014','r2000':'AC1015','r2004':'AC1018'}[parts[-2] if parts[-1]=='corrected' else parts[-1]]
    raw=path.read_bytes();assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==bool(binary)
    tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
    def section(label):
        starts=[i for i,t in enumerate(tags[:-1]) if t.code==0 and t.value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==label]
        assert len(starts)==1
        start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC')
        return tags[start:end]
    header=section('HEADER'); versions=[header[i+1].value for i,t in enumerate(header[:-1]) if t.code==9 and t.value=='$ACADVER' and header[i+1].code==1]
    assert versions==[version]
    typename=('POINT','CIRCLE','ARC')[kind];entities=section('ENTITIES')
    starts=[i for i,t in enumerate(entities) if t.code==0 and t.value==typename];assert len(starts)==1
    start=starts[0];end=next((i for i in range(start+1,len(entities)) if entities[i].code==0),len(entities)); record=entities[start:end]
    names=[t.value for t in record if t.code==430]; expected=['Palette$Blue'] if version=='AC1018' else []
    assert names==expected
    if kind==2:
        angles=[[float(t.value) for t in record if t.code==code] for code in (50,51)]
        assert len(angles[0])==len(angles[1])==1 and math.isclose(angles[0][0],math.degrees(0.25),abs_tol=1e-8) and math.isclose(angles[1][0],math.degrees(1.25),abs_tol=1e-8)
    doc=ezdxf.readfile(path);objects=list(doc.modelspace());assert len(objects)==1
    entity=objects[0];assert entity.dxftype()==typename and entity.dxf.color==3 and entity.dxf.get('true_color',None) is None
    assert tuple(entity.dxf.location if kind==0 else entity.dxf.center)==(1.,2.,3.)
    if kind:assert entity.dxf.radius==4.
    assert entity.dxf.get('color_name',None)==(expected[0] if expected else None)
    result.append({'file':path.name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':version,'peerVersion':doc.dxfversion,'group430':names})
print(json.dumps({'schema':'pre2004-primitive-color-name-controls-v1','ezdxf':ezdxf.__version__,'count':len(result),'outputs':result,'limits':['Generated controls only, no native producer or rendering claim.','ezdxf upgrades AC1014 to AC1015 in memory; physical HEADER is checked independently.']},indent=2))
