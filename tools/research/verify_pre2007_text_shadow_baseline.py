#!/usr/bin/env python3
"""Check generated TEXT shadow baseline with physical tags and ezdxf."""
import argparse, hashlib, io, json
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
if not __debug__: raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--root',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args();root=a.root.resolve();rows=[];mapping={10:'AC1009',12:'AC1014',13:'AC1015',14:'AC1018',15:'AC1021'}
def section(tags,name):
 starts=[i for i in range(len(tags)-1) if tags[i].code==0 and tags[i].value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==name];assert len(starts)==1
 start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
for mode in range(4):
 for v,revision in mapping.items():
  for binary in (False,True):
   f=root/'modes'/f'{mode}-{v}-{int(binary)}.dxf';raw=f.read_bytes();assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary;t=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode())));header=section(t,'HEADER');hdr=[header[i+1].value for i in range(len(header)-1) if header[i].code==9 and header[i].value=='$ACADVER' and header[i+1].code==1];assert hdr==[revision];entities=section(t,'ENTITIES');indices=[i for i,x in enumerate(entities) if x.code==0 and x.value=='TEXT'];assert len(indices)==1;i=indices[0];end=next((j for j in range(i+1,len(entities)) if entities[j].code==0),len(entities));vals=[int(x.value) for x in entities[i:end] if x.code==284];assert vals==([mode] if mode and v==15 else []);doc=ezdxf.readfile(f);items=list(doc.modelspace().query('TEXT'));assert len(items)==1;e=items[0];assert e.dxf.text=='SHADOW TEXT WITNESS' and tuple(e.dxf.insert)==(1.,2.,0.) and e.dxf.height==2.5;assert e.dxf.get('shadow_mode',None)==(mode if mode and v==15 else None);rows.append({'mode':mode,'version':revision,'binary':binary,'group284':vals,'sha256':hashlib.sha256(raw).hexdigest()})
lines=(root/'modes.log').read_text().splitlines();expected={f'{mode}-{v}-{int(binary)}.dxf' for mode in range(4) for v in mapping for binary in (False,True)};assert len(lines)==len(expected)==40 and {x.split()[0] for x in lines}==expected and all(x.split()[1:3]==['1','1'] for x in lines);a.output.write_text(json.dumps({'cases':len(rows),'peer':'ezdxf '+ezdxf.__version__,'rows':rows},indent=2)+'\n');print('PASS',len(rows),'modes/revisions/encodings')
