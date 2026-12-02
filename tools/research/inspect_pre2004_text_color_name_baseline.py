#!/usr/bin/env python3
"""Observe generated ordinary-TEXT color-name downsave on a pinned converter."""
import argparse, hashlib, io, json, os, subprocess
from pathlib import Path
import ezdxf
from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--repo',type=Path,required=True);p.add_argument('--converter',type=Path,required=True);p.add_argument('--output-dir',type=Path,required=True);a=p.parse_args();out=a.output_dir.resolve();out.mkdir(parents=True,exist_ok=True);exe=a.converter.resolve()
sha=lambda x:hashlib.sha256(Path(x).read_bytes()).hexdigest()
repo=a.repo.resolve(); paths=['src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake']; head=subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()
subprocess.run(['git','-C',str(repo),'diff','--quiet','0d3430fb593c72b05a63773fffaad83b8cb552d8',head,'--',*paths],check=True)
subprocess.run(['git','-C',str(repo),'diff','--quiet','HEAD','--',*paths],check=True)
assert not subprocess.check_output(['git','-C',str(repo),'ls-files','--others','--',*paths],text=True).strip()
files=subprocess.check_output(['git','-C',str(repo),'ls-tree','-r','--name-only',head],text=True).splitlines();files=[p for p in files if p in ('CMakeLists.txt','libdxfrw_sources.cmake') or p.startswith(('src/','dwg2dxf/','tests/','cmake/'))];manifest=''.join(f'{p} {sha(repo/p)}\n' for p in files);assert len(files)==791 and manifest==Path('/private/tmp/lineweight-current-provider/791-manifest.txt').read_text()
buildsrc=Path('/private/tmp/lineweight-current-provider/source');cache=Path('/private/tmp/lineweight-current-provider/build/CMakeCache.txt').read_text().splitlines();assert [x.split('=',1)[1] for x in cache if x.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')]==[str(buildsrc)]
buildfiles={p.relative_to(buildsrc).as_posix() for d in ('src','dwg2dxf','tests','cmake') for p in (buildsrc/d).rglob('*') if p.is_file()}|{'CMakeLists.txt','libdxfrw_sources.cmake'};assert buildfiles==set(files)
assert ''.join(f'{p} {sha(buildsrc/p)}\n' for p in files)==manifest
assert sha(exe)=='4ffec7fe2460eca5405642dc85ee55054d1610c7105d3edc0f9e11f5491f1d66'
source=out/'source-r2004.dxf';source.write_text('0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n430\nExampleBook$Amber\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nColor name witness\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n')
assert sha(source)=='ce8cc29bd295e8b474caf23c7ac60831e2cd1d003247f842b3abd2562b0732fc'
env={k:v for k,v in os.environ.items() if not k.startswith('DYLD_')};loader=env.copy();loader['DYLD_PRINT_LIBRARIES']='1';loaded=subprocess.run([str(exe),'--help'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,env=loader);lib=Path('/private/tmp/lineweight-current-provider/install/lib/libdxfrw.3.0.0.dylib');assert sha(lib)=='c2cf22588055049cda939919454b7405a12552eff5f838e7e969335c0dd9ba50' and str(lib).encode() in loaded.stderr;result=[]
for code,flag in [('AC1009','-R12'),('AC1015','-v2000'),('AC1018','-v2004')]:
 for binary in (False,True):
  target=out/(code+('-binary.dxf' if binary else '-ascii.dxf'));cmd=[str(exe),str(source),'-y',flag]+(['-b'] if binary else [])+[str(target)];r=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.PIPE,env=env);assert r.returncode==0,(cmd,r.stderr)
  raw=target.read_bytes();assert raw.startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==binary
  tags=list(binary_tags_loader(raw) if binary else ascii_tags_loader(io.StringIO(raw.decode('utf-8'))))
  def section(name):
   starts=[i for i in range(len(tags)-1) if tags[i].code==0 and tags[i].value=='SECTION' and tags[i+1].code==2 and tags[i+1].value==name];assert len(starts)==1;start=starts[0]+2;end=next(i for i in range(start,len(tags)) if tags[i].code==0 and tags[i].value=='ENDSEC');return tags[start:end]
  header=section('HEADER');assert [header[i+1].value for i in range(len(header)-1) if header[i].code==9 and header[i].value=='$ACADVER' and header[i+1].code==1]==[code]
  entities=section('ENTITIES');starts=[i for i,t in enumerate(entities) if t.code==0 and t.value=='TEXT'];assert len(starts)==1;start=starts[0];end=next((i for i in range(start+1,len(entities)) if entities[i].code==0),len(entities));names=[t.value for t in entities[start:end] if t.code==430];assert names==(['ExampleBook$Amber'] if code=='AC1018' else [])
  doc=ezdxf.readfile(target);texts=list(doc.modelspace().query('TEXT'));assert len(texts)==1 and texts[0].dxf.text=='Color name witness' and tuple(texts[0].dxf.insert)==(1.,2.,0.) and texts[0].dxf.height==2.5
  assert texts[0].dxf.get('color_name',None)==('ExampleBook$Amber' if code=='AC1018' else None)
  result.append({'physicalVersion':code,'binary':binary,'output':str(target),'sha256':sha(target),'group430':names,'peerVersion':doc.dxfversion,'text':texts[0].dxf.text})
report={'schema':'libdxfrw-research-receipt-v1','status':'GENERATED_TEXT_COLOR_NAME_LOSS_BASELINE','supportClaimEffect':'none','candidate':head,'sourceTestManifestSha256':hashlib.sha256(manifest.encode()).hexdigest(),'buildSource':str(buildsrc),'librarySha256':sha(lib),'verifierSha256':sha(Path(__file__)),'sourceSha256':sha(source),'converterSha256':sha(exe),'peer':'ezdxf '+ezdxf.__version__,'results':result,'limits':['Generated source only; no native rendering or universal target representability is claimed.','CLI exposes R12, R2000 and R2004 here; R14 is reserved for direct-writer controls.','This is a baseline of compatible CLI output; it is not a strict-policy or direct-writer test.','The current production/build/test inputs must match the converter source before reusing this observation.']}
report_path=out/'baseline.json';report_path.write_text(json.dumps(report,indent=2)+'\n');print('PASS',report_path,sha(report_path))
