#!/usr/bin/env python3
"""Verify selected prior LWPOLYLINE corrected/modern output in independent peer."""
import hashlib
import io
import json
import sys
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
if sys.flags.optimize:raise RuntimeError('assertions require Python without -O')
root=Path(sys.argv[1]);rows=[]
files=sorted(p for p in root.glob('*.dxf') if p.name.endswith(('-corrected.dxf','-r2000.dxf')))
assert len(files)==36,len(files)
for p in files:
 parts=p.stem.split('-');binary=parts[0]=='binary';weight=int(parts[2]);corrected=parts[3]=='corrected';version='AC1014' if corrected else 'AC1015'
 raw=p.read_bytes();assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary
 tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
 def section(label):
  starts=[i for i,t in enumerate(tags[:-1]) if t.code==0 and t.value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==label];assert len(starts)==1
  start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
 head=section('HEADER');assert [head[i+1].value for i,t in enumerate(head[:-1]) if t.code==9 and t.value=='$ACADVER' and head[i+1].code==1]==[version]
 ent=section('ENTITIES');starts=[i for i,t in enumerate(ent) if t.code==0 and t.value=='LWPOLYLINE'];assert len(starts)==1
 start=starts[0];end=next((i for i in range(start+1,len(ent)) if ent[i].code==0),len(ent));values=[int(t.value) for t in ent[start:end] if t.code==370];assert values==([] if corrected else [weight])
 doc=ezdxf.readfile(p);objects=list(doc.modelspace());assert len(objects)==1 and objects[0].dxftype()=='LWPOLYLINE'
 e=objects[0];assert [tuple(pt[:2]) for pt in e.get_points('xy')]==[(1.,2.),(3.,4.)]
 assert e.dxf.get('lineweight',None)==(None if corrected else weight)
 rows.append({'file':p.name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':version,'peerVersion':doc.dxfversion,'group370':values})
print(json.dumps({'schema':'r14-lwpolyline-lineweight-rebind-v1','ezdxf':ezdxf.__version__,'outputs':rows,'limits':['Generated selected LWPOLYLINE profile only; no native rendering claim.','Physical AC1014 HEADER checked separately; ezdxf normalizes it to AC1015.']},indent=2))
