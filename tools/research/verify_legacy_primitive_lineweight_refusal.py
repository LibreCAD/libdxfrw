#!/usr/bin/env python3
"""Check physical lineweight tags and independent readback of generated controls."""
import hashlib
import io
import json
import math
import sys
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
if sys.flags.optimize:raise RuntimeError('assertions require Python without -O')
root=Path(sys.argv[1]);rows=[]
files=sorted(p for p in root.glob('*.dxf') if p.name.startswith(('direct-','adapter-')) and (p.name.endswith('-corrected.dxf') or p.name.endswith('-r2000.dxf') or p.name.endswith('-r2004.dxf')))
assert len(files)==4896,len(files)
for path in files:
 parts=path.stem.split('-');kind=int(parts[1]);sample=int(parts[3] if parts[0]=='direct' else parts[2]);binary=int(parts[4] if parts[0]=='direct' else parts[3]);rev=parts[-2] if parts[-1]=='corrected' else parts[-1];version={'r12':'AC1009','r14':'AC1014','r2000':'AC1015','r2004':'AC1018'}[rev]
 raw=path.read_bytes();assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==bool(binary)
 tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
 def section(label):
  starts=[i for i,t in enumerate(tags[:-1]) if t.code==0 and t.value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==label];assert len(starts)==1
  start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
 h=section('HEADER');assert [h[i+1].value for i,t in enumerate(h[:-1]) if t.code==9 and t.value=='$ACADVER' and h[i+1].code==1]==[version]
 ent=section('ENTITIES');name=('LINE','CIRCLE','ARC')[kind];starts=[i for i,t in enumerate(ent) if t.code==0 and t.value==name];assert len(starts)==1
 start=starts[0];end=next((i for i in range(start+1,len(ent)) if ent[i].code==0),len(ent));record=ent[start:end];values=[int(t.value) for t in record if t.code==370]
 weight=([0,5,9,13,15,18,20,25,30,35,40,50,53,60,70,80,90,100,106,120,140,158,200,211] if parts[0]=='direct' else [0,35,211])[sample];expected=[weight] if version in ('AC1015','AC1018') else [];assert values==expected,(path,values,expected)
 if kind==2:
  angles=[[float(t.value) for t in record if t.code==code] for code in (50,51)];assert len(angles[0])==len(angles[1])==1 and math.isclose(angles[0][0],math.degrees(.25),abs_tol=1e-8) and math.isclose(angles[1][0],math.degrees(1.25),abs_tol=1e-8)
 doc=ezdxf.readfile(path);entities=list(doc.modelspace());assert len(entities)==1;e=entities[0];assert e.dxftype()==name and e.dxf.color==3
 assert tuple(e.dxf.start if kind==0 else e.dxf.center)==(1.,2.,3.)
 if kind==0:assert tuple(e.dxf.end)==(4.,5.,6.)
 else:assert e.dxf.radius==4.
 assert e.dxf.get('lineweight',None)==(expected[0] if expected else None)
 rows.append({'file':path.name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':version,'peerVersion':doc.dxfversion,'group370':values})
print(json.dumps({'schema':'legacy-primitive-lineweight-controls-v1','ezdxf':ezdxf.__version__,'count':len(rows),'outputs':rows,'limits':['Generated controls only; no native producer or rendering claim.','ezdxf normalizes physical AC1014 to AC1015 in memory; HEADER version is checked separately.']},indent=2))
