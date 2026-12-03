#!/usr/bin/env python3
"""Check generated legacy alpha loss and physical group 440 independently."""
import hashlib
import io
import json
import math
import sys
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
if sys.flags.optimize:
    raise RuntimeError('baseline assertions require Python without -O')
root=Path(sys.argv[1]);rows=[]
for kind,typename in enumerate(('LINE','CIRCLE','ARC')):
 for sample in range(6):
  for v,version in enumerate(('AC1009','AC1014','AC1015','AC1018')):
   for binary in (0,1):
    for lossless in (0,1):
     path=root/f'{kind}-{sample}-{v}-{binary}-{lossless}.dxf';raw=path.read_bytes()
     assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==bool(binary)
     tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
     def section(label):
      starts=[i for i,t in enumerate(tags[:-1]) if t.code==0 and t.value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==label];assert len(starts)==1
      start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
     head=section('HEADER');assert [head[i+1].value for i,t in enumerate(head[:-1]) if t.code==9 and t.value=='$ACADVER' and head[i+1].code==1]==[version]
     ent=section('ENTITIES');starts=[i for i,t in enumerate(ent) if t.code==0 and t.value==typename];assert len(starts)==1
     start=starts[0];end=next((i for i in range(start+1,len(ent)) if ent[i].code==0),len(ent));groups=[int(t.value) for t in ent[start:end] if t.code==440]
     expected=[] if v!=3 or sample==4 else [[0x02000000,0x02000080,0x020000ff,0x02000000,0,0x01000000][sample]]
     assert groups==expected,(path,groups,expected)
     doc=ezdxf.readfile(path);objects=list(doc.modelspace());assert len(objects)==1
     item=objects[0];assert item.dxftype()==typename and item.dxf.color==3
     assert tuple(item.dxf.start if kind==0 else item.dxf.center)==(1.,2.,0.)
     if kind==0:assert tuple(item.dxf.end)==(3.,4.,0.)
     else:assert item.dxf.radius==2.
     if kind==2:assert math.isclose(item.dxf.start_angle,math.degrees(.25),abs_tol=1e-8) and math.isclose(item.dxf.end_angle,math.degrees(1.25),abs_tol=1e-8)
     assert item.dxf.get('transparency',None)==(expected[0] if expected else None)
     rows.append({'file':path.name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':version,'peerVersion':doc.dxfversion,'group440':groups})
print(json.dumps({'schema':'legacy-primitive-alpha-baseline-v1','ezdxf':ezdxf.__version__,'outputs':rows,'limits':['Generated direct writes only; no native producer, rendering, inherited interpretation or general version claim.','Physical AC1014 is checked in HEADER; ezdxf normalizes it to AC1015 in memory.']},indent=2))
