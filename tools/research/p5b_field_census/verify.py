#!/usr/bin/env python3
"""Repeat selected AC1021 FIELD identity/owner census; no wire/output claim."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

if not __debug__:
    raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--codec-repo',type=Path,required=True)
p.add_argument('--source',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args(); root=a.codec_repo.resolve(); source=a.source.resolve(); out=a.output.resolve(); out.parent.mkdir(parents=True,exist_ok=True)
sha=lambda path:hashlib.sha256(Path(path).read_bytes()).hexdigest()
def run(*cmd,**kw):return subprocess.run([str(x) for x in cmd],check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,**kw)
def git(*cmd):return run('git','-C',root,*cmd,text=True).stdout.strip()
head=git('rev-parse','HEAD'); base='0d3430fb593c72b05a63773fffaad83b8cb552d8'
inputs=['src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake']
run('git','-C',root,'diff','--quiet',base,head,'--',*inputs)
run('git','-C',root,'diff','--quiet','HEAD','--',*inputs)
assert not git('ls-files','--others','--',*inputs),'Untracked or ignored relevant input'
assert sha(source)=='7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1'
assert source.read_bytes()[:6]==b'AC1021'
tracked=git('ls-tree','-r','--name-only',head).splitlines()
fixed={'CMakeLists.txt','libdxfrw_sources.cmake'}
paths=[x for x in tracked if x in fixed or x.startswith(('src/','dwg2dxf/','cmake/','tests/'))]
manifest=''.join(f'{path} {sha(root/path)}\n' for path in paths)
assert len(paths)==791 and manifest==Path('/private/tmp/lineweight-current-provider/791-manifest.txt').read_text()
assert hashlib.sha256(manifest.encode()).hexdigest()=='cc5860956912f58e2824fabb11a9bd60644511a73faf6842f309748f15e8a8cb'
build=Path('/private/tmp/p5b-e51-clean-build')
cache=(build/'CMakeCache.txt').read_text()
assert 'CMAKE_HOME_DIRECTORY:INTERNAL='+str(root) in cache
assert 'BUILD_SHARED_LIBS:UNINITIALIZED=ON' in cache and 'LIBDXFRW_BUILD_DWG2DXF:BOOL=ON' in cache; obj=build/'dwg2dxf/CMakeFiles/dwg2dxf.dir'
artifacts={obj/'dx_iface.cpp.o':'ae425092ceb9bce7e2dfc98d1d25e1d48fba7b17059fdbe27b5f34b489eca7eb',obj/'dx_batch_output_names.cpp.o':'071aa5b2bc37c740f31ae1c58b3d3054148c998510a414e330c57572ba2a0869',build/'libdxfrw.3.0.0.dylib':'c2cf22588055049cda939919454b7405a12552eff5f838e7e969335c0dd9ba50',build/'dwg2dxf/dwg2dxf':'649c79c6cde8430f68f02ad09336af75acd2f25f0f67ac6a6de0d8a3f15d66f5',Path('/opt/homebrew/bin/dwgread'):'536eef295f1dfdc2e63b4f1cd2961905f98c55bbd1fe017ef3574c0f1345f1ff'}
for path,digest in artifacts.items():assert sha(path)==digest,str(path)
with tempfile.TemporaryDirectory(prefix='p5b-field-census-',dir=out.parent) as d:
 t=Path(d); probe=t/'probe'; peer=t/'peer.json'; target=t/'target.dxf'; target.write_bytes(b'P5B_EXISTING_DESTINATION\n')
 run('c++','-std=c++17','-Wall','-Wextra','-pedantic','-Werror','-I',root/'src','-I',root/'dwg2dxf',root/'tools/research/p5b_field_census/probe.cpp',obj/'dx_iface.cpp.o',obj/'dx_batch_output_names.cpp.o','-L'+str(build),'-ldxfrw','-Wl,-rpath,'+str(build),'-o',probe)
 local=run(probe,source,text=True); run('/opt/homebrew/bin/dwgread','-O','minJSON','-o',peer,source)
 records=json.loads(peer.read_text())['OBJECTS']; fs=[x for x in records if x.get('object')=='FIELD']; ls=[x for x in records if x.get('object')=='FIELDLIST']; assert len(fs)==162 and len(ls)==1
 peerfields={x['handle'][-1]:x for x in fs}; assert len(peerfields)==162
 lines=[x.split() for x in local.stdout.splitlines()]; heads=[x for x in lines if x[0]=='LIST']; assert heads==[['LIST','DBD3','C','162']]
 owner_rows=[x for x in lines if x[0]=='OWNER']; owners={int(x[1],16):(int(x[2],16),int(x[3])) for x in owner_rows}
 assert len(owner_rows)==len(owners)==162 and set(owners)==set(peerfields)
 assert all(validated==1 and peerfields[h]['ownerhandle'][-1]==owner for h,(owner,validated) in owners.items())
 members=[int(x[1],16) for x in lines if x[0]=='MEMBER']; typed=[int(x[1],16) for x in lines if x[0]=='TYPED']; rows=[x for x in lines if x[0]=='FIELD']; pub={int(x[1],16):int(x[2]) for x in rows}
 independent=[x[-1] for x in ls[0]['fields']];assert ls[0]['handle'][-1]==0xDBD3 and ls[0]['ownerhandle'][-1]==0xC
 assert len(members)==len(set(members))==len(pub)==len(rows)==162 and members==independent and set(pub)==set(peerfields)==set(members)
 assert len(typed)==len(set(typed))==96 and set(typed)=={h for h,v in pub.items() if v==2}
 raw=[h for h,v in pub.items() if v==1]; assert len(raw)==66 and all(v in (1,2) for v in pub.values())
 evaluator=collections.Counter(peerfields[h].get('id') for h in raw); assert evaluator=={'AcObjProp.16.2':38,'AcObjProp':19,'AcSm':9}
 cli=subprocess.run([str(build/'dwg2dxf/dwg2dxf'),str(source),'-y','-v2007',str(target)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
 assert cli.returncode==1 and 'FIELD/FIELDLIST carriers have no qualified DXF serializer' in cli.stderr and target.read_bytes()==b'P5B_EXISTING_DESTINATION\n'
 owner_paths=['src/intern/dwgreader.cpp','src/drw_objects.cpp','src/drw_objects.h','src/intern/dwgbuffer.cpp','src/libdxfrw.cpp','dwg2dxf/dx_iface.cpp','dwg2dxf/dx_iface.h']
 result={'schema':'libdxfrw-research-receipt-v1','slice':'P5-B.1.s01','status':'SELECTED_AC1021_FIELD_IDENTITY_OWNER_INVENTORY','supportClaimEffect':'none','codecCommit':head,'buildSourceCommit':'e51d654c9ba82e09e690ddc8ea3250408993269c','sourceEquivalentBaselineCommit':base,'sourceTestInputManifestSha256':hashlib.sha256(manifest.encode()).hexdigest(),'buildProvenance':'Fresh Ninja Release shared build in /private/tmp/p5b-e51-clean-build, configured against e51; production/build/test inputs also match the checked current HEAD. Original configure and build logs retained externally.','buildLogs':{'configureSha256':sha('/private/tmp/p5b-e51-configure.log'),'buildSha256':sha('/private/tmp/p5b-e51-build.log')},'sourceSha256':sha(source),'sourceProfile':'AutoCAD 2007 AppInfo 17.0.48.0; AC1021 metric blocks and tables, source attribution from prior receipt','peer':'LibreDWG dwgread 0.14 minJSON; evaluator labels are peer observations, not independently established semantic values','owners':{x:sha(root/x) for x in owner_paths},'ownerRoles':{'src/intern/dwgreader.cpp':'custom-class FIELD/FIELDLIST dispatch, publication and typed/raw fallback','src/drw_objects.cpp':'DRW_Field and DRW_FieldList DWG parsing, bounded body/string streams and handle tails','src/intern/dwgbuffer.cpp':'DWG bit/string-buffer framing','src/libdxfrw.cpp':'DXF processField/processFieldList and writeField/writeFieldList','dwg2dxf/dx_iface.cpp':'adapter field retention and strict output preflight','dwg2dxf/dx_iface.h':'output phase and table-content profile gate'},'result':{'fieldCount':162,'fieldListHandle':'0xDBD3','fieldListOwner':'0xC','orderedUniqueMembers':162,'orderedFieldList':[f'0x{h:X}' for h in members],'typedAndRaw':96,'rawOnly':66,'rawEvaluatorCounts':dict(evaluator),'fieldOwnerAgreementCount':len(owners),'fieldOwnerEvidence':'Every local publication has validated common-link evidence and the same parent handle as the separate LibreDWG decoder; this is not an independent physical-token proof.','rawOnlyIdentities':[{'handle':f'0x{h:X}','ownerHandle':f'0x{owners[h][0]:X}','peerEvaluator':peerfields[h].get('id')} for h in sorted(raw)],'strictCliExit':cli.returncode,'strictCliDiagnostic':'FIELD/FIELDLIST carriers have no qualified DXF serializer','existingDestinationPreserved':True},'artifacts':{str(k):v for k,v in artifacts.items()},'priorReceipts':['docs/research/p5-ac1021-field-cross-source-carrier-inventory-2026-11-17.json','docs/research/p5-ac1021-field-oda-edited-dxf-producer-2026-11-28.json','docs/research/p5-ac1021-metric-field-physical-peer-spans-2026-11-27.json'],'priorReceiptSha256':{x:sha(root/x) for x in ['docs/research/p5-ac1021-field-cross-source-carrier-inventory-2026-11-17.json','docs/research/p5-ac1021-field-oda-edited-dxf-producer-2026-11-28.json','docs/research/p5-ac1021-metric-field-physical-peer-spans-2026-11-27.json']},'priorReceiptsNote':'These historical receipts supply source attribution, edited-source observations and selected frame spans; this verifier does not rerun those producer and physical-span analyses.','probeSha256':sha(root/'tools/research/p5b_field_census/probe.cpp'),'verifierSha256':sha(Path(__file__)),'limits':['The forwarding dx_iface subclass observes FIELD publication and calls the base handler; its dynamic type is not the ordinary CLI type, so this census is not a same-instance output proof.','LibreDWG independently supplies FIELD identities, ordered FIELDLIST membership and evaluator labels; unsupported values and body/string distinctions remain unresolved.','Original producer file stays external; no sample or derived drawing is committed. Existing source attribution and historical ODA edited-source receipts are retained.','The source-sensitive inventory must be rerun or reopened after any relevant production, test or build input changes; this selected profile does not close the producer discriminator, string spans, graph/output or native gates.']}
 out.write_text(json.dumps(result,indent=2)+'\n');print('PASS',out,sha(out))
