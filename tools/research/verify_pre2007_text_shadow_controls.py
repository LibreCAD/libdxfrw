#!/usr/bin/env python3
"""Verify generated ordinary TEXT shadow controls via physical tags and ezdxf."""
import argparse,hashlib,io,json
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('directory',type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args();root=a.directory.resolve();rows=[]
for mode in (1,2,3):
 for encoding in ('ascii','binary'):
  for policy in ('compatible','lossless'):
   for route in ('direct0','direct1','direct2','direct3','adapter-compatible','adapter-strict'):
    for rev,version in (('r12','AC1009'),('r14','AC1014'),('r2000','AC1015'),('r2004','AC1018'),('r2007','AC1021')):
     name=f'{mode}-{encoding}-{policy}-{route}-{rev}.dxf';path=root/name;raw=path.read_bytes();binary=encoding=='binary';assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary
     tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
     def section(name):
      starts=[i for i in range(len(tags)-1) if tags[i].code==0 and tags[i].value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==name];assert len(starts)==1;start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
     h=section('HEADER');assert [h[i+1].value for i in range(len(h)-1) if h[i].code==9 and h[i].value=='$ACADVER' and h[i+1].code==1]==[version]
     ents=section('ENTITIES');starts=[i for i,t in enumerate(ents) if t.code==0 and t.value=='TEXT'];assert len(starts)==1;start=starts[0];end=next((i for i in range(start+1,len(ents)) if ents[i].code==0),len(ents));values=[int(t.value) for t in ents[start:end] if t.code==284];modern=rev=='r2007';assert values==([mode] if modern else [])
     doc=ezdxf.readfile(path);texts=list(doc.modelspace().query('TEXT'));assert len(texts)==1;text=texts[0];assert text.dxf.text=='HIDDEN' and tuple(text.dxf.insert)==(1.,2.,0.) and text.dxf.height==2.5 and text.dxf.style.upper()=='STANDARD';assert text.dxf.get('shadow_mode',None)==(mode if modern else None)
     rows.append({'path':name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':version,'peerVersion':doc.dxfversion,'physicalGroup284':values,'peerValue':text.dxf.get('shadow_mode',None)})
assert len(rows)==360
r={'schema':'libdxfrw-research-receipt-v1','status':'SELECTED_TEXT_SHADOW_READBACK','peer':'ezdxf '+ezdxf.__version__,'count':len(rows),'results':rows,'limits':['Generated ordinary TEXT with shadowHandle=0 only; no native rendering, general representation or shadowHandle claim.','Actual HEADER version separately parsed; ezdxf normalizes AC1014 to AC1015 in memory.','Zero omission does not establish physical missing-versus-explicit-zero preservation.']};a.output.write_text(json.dumps(r,indent=2)+'\n');print('PASS',len(rows),a.output)
