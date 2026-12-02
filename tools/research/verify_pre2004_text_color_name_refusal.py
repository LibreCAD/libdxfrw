#!/usr/bin/env python3
"""Check physical and independent readback of retained TEXT color-name controls."""
import argparse, hashlib, io, json
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser(description=__doc__);p.add_argument('directory',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();root=a.directory.resolve()
expected={}
for encoding in ('ascii','binary'):
 for policy in ('compatible','lossless'):
  prefix=encoding+'-'+policy+'-'
  for route in range(4):
   for ver,revision in [('r12','AC1009'),('r14','AC1014'),('r2000','AC1015')]:expected[prefix+'direct'+str(route)+'-'+ver+'-corrected.dxf']=(revision,'')
   expected[prefix+'direct'+str(route)+'-r2004.dxf']=('AC1018','ExampleBook$Amber')
  for mode in ('strict','compatible'):
   for ver,revision in [('r12','AC1009'),('r14','AC1014'),('r2000','AC1015')]:expected[prefix+'adapter-'+mode+'-'+ver+'-corrected.dxf']=(revision,'')
   expected[prefix+'adapter-'+mode+'-r2004.dxf']=('AC1018','ExampleBook$Amber')
assert len(expected)==96
results=[]
for name,(revision,color_name) in sorted(expected.items()):
 path=root/name;raw=path.read_bytes();binary=name.startswith('binary-');assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary
 tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
 def section(name):
  starts=[i for i in range(len(tags)-1) if tags[i].code==0 and tags[i].value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==name];assert len(starts)==1;start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
 header=section('HEADER');assert [header[i+1].value for i in range(len(header)-1) if header[i].code==9 and header[i].value=='$ACADVER' and header[i+1].code==1]==[revision]
 ents=section('ENTITIES');starts=[i for i,t in enumerate(ents) if t.code==0 and t.value=='TEXT'];assert len(starts)==1;start=starts[0];end=next((i for i in range(start+1,len(ents)) if ents[i].code==0),len(ents));assert [t.value for t in ents[start:end] if t.code==430]==([color_name] if color_name else [])
 doc=ezdxf.readfile(path);entities=list(doc.modelspace().query('TEXT'));assert len(entities)==1;text=entities[0]
 assert text.dxf.text=='HIDDEN' and tuple(text.dxf.insert)==(1.,2.,0.) and text.dxf.height==2.5 and text.dxf.style.upper()=='STANDARD'
 assert text.dxf.get('color_name','')==color_name
 results.append({'path':name,'sha256':hashlib.sha256(raw).hexdigest(),'physicalVersion':revision,'peerVersion':doc.dxfversion,'colorName':color_name})
report={'schema':'libdxfrw-research-receipt-v1','status':'SELECTED_TEXT_COLOR_NAME_READBACK','peer':'ezdxf '+ezdxf.__version__,'count':len(results),'results':results,'limits':['Generated control outputs only; no native rendering or universal format representability claim.','Physical $ACADVER is checked separately; ezdxf normalizes AC1014 to AC1015 in memory.']}
a.output.write_text(json.dumps(report,indent=2)+'\n');print('PASS',len(results),a.output)
