#!/usr/bin/env python3
import argparse,hashlib,io,json
from pathlib import Path
from ezdxf.lldxf.tagger import ascii_tags_loader,binary_tags_loader
import ezdxf
if not __debug__: raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();root=a.root.resolve();out=[]
for line in (root/'sentinel-runs.log').read_text().splitlines():
 parts=line.split();name=parts[0];ok=int(parts[1]);f=root/'sentinel-output'/name
 if not ok:out.append({'file':name,'success':False,'diag':parts[3] if len(parts)>3 else ''});continue
 raw=f.read_bytes();binary=raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00');tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))));v=[tags[i+1].value for i in range(len(tags)-1) if tags[i].code==9 and tags[i].value=='$ACADVER'];i=next(i for i,t in enumerate(tags) if t.code==0 and t.value=='TEXT');end=next((j for j in range(i+1,len(tags)) if tags[j].code==0),len(tags));fields={str(c):[int(t.value) for t in tags[i:end] if t.code==c] for c in (370,440)};d=ezdxf.readfile(f);e=next(x for x in d.entities if x.dxftype()=='TEXT');assert e.dxf.text=='WITNESS' and tuple(e.dxf.insert)==(1.,2.,0.) and e.dxf.height==2.5
 out.append({'file':name,'success':True,'version':v,'fields':fields,'peerTransparency':e.dxf.get('transparency'),'peerLineweight':e.dxf.get('lineweight'),'sha256':hashlib.sha256(raw).hexdigest()})
a.output.write_text(json.dumps({'cases':len(out),'peer':'ezdxf '+ezdxf.__version__,'records':out},indent=2)+'\n');print('PASS',len(out),a.output)
