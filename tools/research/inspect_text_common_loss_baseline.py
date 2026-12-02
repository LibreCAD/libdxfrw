#!/usr/bin/env python3
import argparse,hashlib,io,json
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
if not __debug__:raise SystemExit('Run without Python optimization')
parser=argparse.ArgumentParser();parser.add_argument('directory',type=Path);parser.add_argument('--output',required=True,type=Path);args=parser.parse_args();root=args.directory.resolve();rows=[];mapping={10:'AC1009',12:'AC1014',13:'AC1015',14:'AC1018'}
for field,group,value in ((0,420,0x1276ab),(1,440,0x02000080),(2,370,25)):
 for v,revision in mapping.items():
  for binary in (False,True):
   path=root/f'{field}-{v}-{int(binary)}.dxf';raw=path.read_bytes();assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary
   tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode())))
   def section(name):
    starts=[i for i in range(len(tags)-1) if tags[i].code==0 and tags[i].value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==name];assert len(starts)==1;start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
   header=section('HEADER');assert [header[i+1].value for i in range(len(header)-1) if header[i].code==9 and header[i].value=='$ACADVER' and header[i+1].code==1]==[revision]
   ents=section('ENTITIES');starts=[i for i,t in enumerate(ents) if t.code==0 and t.value=='TEXT'];assert len(starts)==1;start=starts[0];end=next((i for i in range(start+1,len(ents)) if ents[i].code==0),len(ents));physical=[int(t.value) for t in ents[start:end] if t.code==group]
   present=(v>=14 if field in (0,1) else v>=13);assert physical==([value] if present else [])
   doc=ezdxf.readfile(path);items=list(doc.modelspace().query('TEXT'));assert len(items)==1;text=items[0];assert text.dxf.text=='LEGACY APPEARANCE WITNESS' and tuple(text.dxf.insert)==(1.,2.,0.) and text.dxf.height==2.5
   attr={0:'true_color',1:'transparency',2:'lineweight'}[field];peer=text.dxf.get(attr,None);assert (peer==value if present else (peer is None or (field==2 and peer<0))),(path,peer)
   rows.append({'field':['truecolor','transparency','lineweight'][field],'physicalVersion':revision,'peerVersion':doc.dxfversion,'encoding':'binary' if binary else 'ascii','physicalGroup':group,'physicalValues':physical,'peerValue':peer,'sha256':hashlib.sha256(raw).hexdigest(),'path':str(path)})
assert len(rows)==24
p=args.output;p.write_text(json.dumps({'status':'OBSERVED_SELECTED_LEGACY_TEXT_LOSSES','ezdxfVersion':ezdxf.__version__,'count':len(rows),'rows':rows,'limits':['Generated single-field direct writer controls; no native, rendering or general DXF representability claim.','Physical $ACADVER checked independently; ezdxf normalizes AC1014 to AC1015 in memory.']},indent=2)+'\n');print('PASS',len(rows),p)
