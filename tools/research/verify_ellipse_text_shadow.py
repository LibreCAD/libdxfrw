#!/usr/bin/env python3
"""Pin a selected LibreCAD ELLIPSE/XDATA input and run both providers.

This is a generated axial AC1015 ASCII input and headless existing test, not a
native producer, GUI rendering, or general ELLIPSE qualification. Requires ezdxf.
"""
import argparse
import ast
import hashlib
import io
import json
import os
from pathlib import Path
import re
import subprocess

import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader

if not __debug__:
    raise SystemExit('Run without Python optimization; checks require assertions')

TEST = 'ELLIPSE elevation is owned independently of application XDATA'
SOURCE_SHA = 'e43179c717b8dcf1b9e16674f2645fbd3e6685852e78afd3e53dbe617661193c'
MANIFEST_SHA = '83d4e0d6c44484826848c51da80e341221f14935a139bbdbbc116fddf9937bef'
OWNERS = {
 'librecad/src/lib/filters/tests/dxf_roundtrip_tests.cpp': 'fb1683b9754c4a9ea55c813b98528c247c8b731cf412a0e63a1a838271142d98',
 'librecad/src/lib/filters/rs_filterdxfrw.cpp': 'ae598fb0c9d6ac9ed6d0bca3766bf4a2764972e5cbe4f35920509af1f8bf249b',
 'librecad/src/lib/engine/document/entities/rs_entity.cpp': 'e25470412edbaa1f38ff33a94f5f42fe5d5050a2effbd906778cc50060d3fcce',
 'librecad/src/lib/engine/document/entities/rs_entity.h': '6288aef444cfe1ee4249bff8038a6d68aa7b164d7677f9298491b1060f988114',
 'librecad/src/lib/engine/document/entities/rs_ellipse.cpp': '54704a193d1318085ae7eb033b4b92d872a480e9a3ab776f638e5b75b7902656',
 'librecad/src/lib/engine/document/entities/lc_drw_sidecar.h': 'c50a57f91ad1501ca3449b4521c990943a9eb880b481cb843ae181f82abf39dd',
 'librecad/src/lib/engine/document/lc_dwgadvancedmetadata.h': 'e2e7470a00e3cf553912ab4fa13b6b22d8b864a96a59f22c3079812ffd5043e2',
 'librecad/src/lib/modification/rs_modification.cpp': '5f8c1f68775b7047f79d3e29aadccaba447cb7b5d070d623f6db84da43ae95c4',
}


def sha(path):
 return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def manifest(root):
 paths=[]
 for directory in ('src','dwg2dxf','cmake'):
  paths.extend(p for p in (root/directory).rglob('*') if p.is_file())
 paths.extend(root/p for p in ('CMakeLists.txt','libdxfrw_sources.cmake') if (root/p).is_file())
 lines=''.join(f'{p.relative_to(root).as_posix()} {sha(p)}\n' for p in sorted(paths))
 return len(paths),hashlib.sha256(lines.encode()).hexdigest()


def check_source(path):
 raw=path.read_text();tags=list(ascii_tags_loader(io.StringIO(raw)))
 index=next(i for i,t in enumerate(tags) if t.code==0 and t.value=='ELLIPSE')
 end=next(i for i in range(index+1,len(tags)) if tags[i].code==0)
 assert not any(t.code in (5,330,360) for t in tags[index:end])
 d=ezdxf.readfile(path); assert d.dxfversion=='AC1015'
 entities=list(d.modelspace());assert len(entities)==1 and entities[0].dxftype()=='ELLIPSE'
 e=entities[0];assert tuple(e.dxf.center)==(2.,3.,7.);assert tuple(e.dxf.major_axis)==(4.,0.,0.)
 assert e.dxf.ratio==0.5 and tuple(e.dxf.extrusion)==(0.,0.,1.)
 xdata=[(t.code,tuple(t.value)) for t in e.get_xdata('LibreCAD_ELLIPSE_WCS')]
 assert xdata==[(1010,(2.,3.,77.)),(1011,(4.,0.,0.)),(1012,(0.,0.,1.))]
 audit=d.audit();assert not audit.errors and not audit.fixes
 return {'dxfVersion':d.dxfversion,'entity':'ELLIPSE','center':list(e.dxf.center),
         'majorAxis':list(e.dxf.major_axis),'ratio':e.dxf.ratio,'extrusion':list(e.dxf.extrusion),
         'application':'LibreCAD_ELLIPSE_WCS','applicationData':xdata,'sourceHandleAndOwnerTags':'absent',
         'peerAuditErrors':len(audit.errors),'peerAuditFixes':len(audit.fixes)}


def main():
 ap=argparse.ArgumentParser(description=__doc__)
 for name in ('consumer-root','codec-root','bundled-binary','system-binary','codec-lib','output-dir'):
  ap.add_argument('--'+name,required=True,type=Path)
 a=ap.parse_args();a.output_dir.mkdir(parents=True,exist_ok=True)
 assert manifest(a.codec_root)==(270,MANIFEST_SHA)
 for name,digest in OWNERS.items():assert sha(a.consumer_root/name)==digest,name
 assert sha(a.bundled_binary)=='078a7a620bc6b6904c59001853ada328d506fa97f00b8da8ccc728e1ecd012d0'
 assert sha(a.system_binary)=='76d9dd1cc0e9539719d0ef4e4896e38cc8a88f97d9801789b6eb497df2a27f92'
 assert sha(a.codec_lib)=='6a448231948917c4cc3f4a6f47625dc1ed6ab0f11e5bbe1b1a9c599eef0c8351'
 text=(a.consumer_root/'librecad/src/lib/filters/tests/dxf_roundtrip_tests.cpp').read_text()
 start=text.index('TEST_CASE("'+TEST+'"');end=text.index('  RS_Graphic graphic;',start)
 expression=text[start:end].split('out << ',1)[1].split(';',1)[0]
 fixture=''.join(ast.literal_eval(part) for part in re.findall(r'"(?:[^"\\]|\\.)*"',expression))
 source=a.output_dir/'source.dxf';source.write_text(fixture);assert sha(source)==SOURCE_SHA
 peer=check_source(source)
 for label,old,new in [('geometry','\n30\n7\n','\n30\n8\n'),('application','\n1030\n77\n','\n1030\n78\n')]:
  assert fixture.count(old)==1
  mutant=a.output_dir/(label+'-mutant.dxf');mutant.write_text(fixture.replace(old,new,1))
  try:check_source(mutant)
  except AssertionError:pass
  else:raise AssertionError(label+' mutation was not rejected')
 assert check_source(source)==peer
 reports={}
 for label,binary in [('bundled',a.bundled_binary),('installed',a.system_binary)]:
  env=os.environ.copy();env['QT_QPA_PLATFORM']='offscreen'
  if label=='installed':env['DYLD_LIBRARY_PATH']=str(a.codec_lib.parent.resolve());env['DYLD_PRINT_LIBRARIES']='1'
  cmd=[str(binary.resolve()),TEST,'--reporter','compact'];p=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,check=False)
  log=a.output_dir/(label+'.log');log.write_bytes(p.stdout);out=p.stdout.decode(errors='replace')
  assert p.returncode==0 and 'All tests passed (110 assertions in 1 test case)' in out
  if label=='installed':assert str(a.codec_lib.resolve()) in out
  reports[label]={'binary':str(binary.resolve()),'binarySha256':sha(binary),'log':str(log),'logSha256':sha(log),'exit':p.returncode,'assertions':110}
 result={'sourceSha256':sha(source),'sourceBytes':len(source.read_bytes()),'sourcePeer':peer,'peerVersion':ezdxf.__version__,
         'mutatedGeometryAndApplicationValues':'rejected; unchanged retry passed','codecBuildInputManifestSha256':MANIFEST_SHA,
         'consumerOwnerHashes':OWNERS,'providers':reports,'installedLibrarySha256':sha(a.codec_lib),
         'limits':['Generated axial ASCII fixture; no independently produced source, GUI, native render or Binary qualification.',
                   'Existing test checks its own temporary output then deletes it; independent peer observes input only.',
                   'No provider discrepancy or unresolved output/native parent gate is implied.']}
 (a.output_dir/'result.json').write_text(json.dumps(result,indent=2)+'\n')
 print('PASS: source/peer/mutants and bundled/installed ELLIPSE controls')


if __name__=='__main__':main()
