#!/usr/bin/env python3
"""Verify retained ordinary-TEXT R12 refusal/correction and modern visibility."""
import argparse,hashlib,io,json
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('directory',type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args();root=a.directory.resolve();rows=[]
expected={f'{encoding}-{route}-{suffix}.dxf' for encoding in ('ascii','binary') for route in ('direct0','direct1','direct2','direct3','adapter') for suffix in ('r12-corrected','r14-hidden','r14-visible','r2000-hidden','r2000-visible')}
assert len(expected)==50
for name in sorted(expected):
 path=root/name;raw=path.read_bytes();binary=name.startswith('binary-');assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary
 tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
 def section(name):
  starts=[i for i in range(len(tags)-1) if tags[i].code==0 and tags[i].value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==name];assert len(starts)==1;start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
 header=section('HEADER');version='AC1009' if '-r12-' in name else 'AC1014' if '-r14-' in name else 'AC1015';assert [header[i+1].value for i in range(len(header)-1) if header[i].code==9 and header[i].value=='$ACADVER' and header[i+1].code==1]==[version]
 entities=section('ENTITIES');starts=[i for i,t in enumerate(entities) if t.code==0 and t.value=='TEXT'];assert len(starts)==1;start=starts[0];end=next((i for i in range(start+1,len(entities)) if entities[i].code==0),len(entities));vis=[int(t.value) for t in entities[start:end] if t.code==60];hidden='-hidden' in name;assert vis==([1] if hidden else [])
 doc=ezdxf.readfile(path);texts=list(doc.modelspace().query('TEXT'));assert len(texts)==1;text=texts[0];assert text.dxf.text=='HIDDEN' and tuple(text.dxf.insert)==(1.,2.,0.) and text.dxf.height==2.5;assert text.dxf.get('invisible',0)==int(hidden);assert version!='AC1009' or not text.dxf.hasattr('invisible')
 rows.append({'path':name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':version,'peerVersion':doc.dxfversion,'hidden':hidden})
r={'schema':'libdxfrw-research-receipt-v1','status':'SELECTED_R12_TEXT_VISIBILITY_READBACK','count':len(rows),'peer':'ezdxf '+ezdxf.__version__,'results':rows,'limits':['Generated selected controls only; no native producer/rendering qualification.','Physical header is inspected as group/value pairs; ezdxf normalizes AC1014 to AC1015 in memory.']};a.output.write_text(json.dumps(r,indent=2)+'\n');print('PASS',len(rows),a.output)
