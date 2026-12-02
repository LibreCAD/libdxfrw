#!/usr/bin/env python3
"""Repeat selected AC1021 FIELD identity/owner census; no wire/output claim."""
import argparse
import collections
import copy
import hashlib
import json
import os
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
assert head=='cd35c5f265c14e30a6e9a811ae997b277171affb', 'unexpected candidate parent'
changed=set(git('diff','--name-only','HEAD','--','src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake').splitlines())
assert changed=={'src/libdxfrw.cpp','tests/dwg_entity_table_ref_diagnostic_tests.cpp'},changed
assert sha(root/'src/libdxfrw.cpp')=='821f98e004cd1ceb0ee58a83e060e3b5b75ff8fe7678a1dc59f1dbf7eac46f01' and sha(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')=='edd67b9d2b2470f2a4577dd466ee70e7baddca1c99a267020d3caccc97894c9a'
run('git','-C',root,'diff','--quiet','HEAD','--','tools/research/p5b_field_census','tools/research/p6c_2025_identity','tools/research/p6_ac1032_table_roundtrip_owner_probe.py')
assert not git('ls-files','--others','--',*inputs),'Untracked or ignored relevant input'
assert sha(source)=='7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1'
assert source.read_bytes()[:6]==b'AC1021'
tracked=git('ls-tree','-r','--name-only',head).splitlines()
fixed={'CMakeLists.txt','libdxfrw_sources.cmake'}
paths=[x for x in tracked if x in fixed or x.startswith(('src/','dwg2dxf/','cmake/','tests/'))]
manifest=''.join(f'{path} {sha(root/path)}\n' for path in paths)
assert len(paths)==791 and manifest==Path('/private/tmp/text-color-791-manifest.txt').read_text()
assert hashlib.sha256(manifest.encode()).hexdigest()=='773db0e9a2a579fcc5dd363c2a5490eebd095ba7f539d46e67a588651d00b9c1'
build=Path('/private/tmp/text-color-identity-fixed-build')
cache=(build/'CMakeCache.txt').read_text()
assert [v.split('=',1)[1] for v in cache.splitlines() if v.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')]==[str(root)], 'build source cache mismatch'
assert 'BUILD_SHARED_LIBS:UNINITIALIZED=ON' in cache and 'CMAKE_BUILD_TYPE:STRING=Release' in cache and 'CMAKE_CXX_FLAGS_RELEASE:STRING=-O3 -DNDEBUG' in cache and 'LIBDXFRW_BUILD_DWG2DXF:BOOL=ON' in cache
assert sha(build/'CMakeCache.txt')=='9ae4f4ea4f46e9f262eeb94682f9a0a38e80366fa29b0a7df8abe70a2886c806', 'unexpected cache hash'
assert 'BUILD_SHARED_LIBS:UNINITIALIZED=ON' in cache and 'LIBDXFRW_BUILD_DWG2DXF:BOOL=ON' in cache; obj=build/'dwg2dxf/CMakeFiles/dwg2dxf.dir'
artifacts={obj/'dx_iface.cpp.o':'ae425092ceb9bce7e2dfc98d1d25e1d48fba7b17059fdbe27b5f34b489eca7eb',obj/'dx_batch_output_names.cpp.o':'071aa5b2bc37c740f31ae1c58b3d3054148c998510a414e330c57572ba2a0869',build/'libdxfrw.3.0.0.dylib':'2f2b530eb820749a3850e300901b6d8fcf00af96dc0574581da59f49e20f1c6d',build/'dwg2dxf/dwg2dxf':'3760a3a4af856d11f907049d4fc48e7cd7d188735307c54f0288777a253090fa',Path('/opt/homebrew/bin/dwgread'):'536eef295f1dfdc2e63b4f1cd2961905f98c55bbd1fe017ef3574c0f1345f1ff'}
for path,digest in artifacts.items():assert sha(path)==digest,str(path)
env=os.environ.copy();env['DYLD_PRINT_LIBRARIES']='1'
def check_loader(stderr):
 loaded=[line.rsplit(' ',1)[-1] for line in stderr.splitlines() if line.startswith('dyld[') and '/libdxfrw.' in line]
 assert loaded==[str(build/'libdxfrw.3.0.0.dylib')],loaded

with tempfile.TemporaryDirectory(prefix='p5b-field-census-',dir=out.parent) as d:
 t=Path(d); probe=t/'probe'; peer=t/'peer.json'; target=t/'target.dxf'; target.write_bytes(b'P5B_EXISTING_DESTINATION\n')
 run('c++','-std=c++17','-Wall','-Wextra','-pedantic','-Werror','-I',root/'src','-I',root/'dwg2dxf',root/'tools/research/p5b_field_census/probe.cpp',obj/'dx_iface.cpp.o',obj/'dx_batch_output_names.cpp.o','-L'+str(build),'-ldxfrw','-Wl,-rpath,'+str(build),'-o',probe)
 local=run(probe,source,text=True,env=env);check_loader(local.stderr); run('/opt/homebrew/bin/dwgread','-O','minJSON','-o',peer,source)
 records=json.loads(peer.read_text())['OBJECTS']; fs=[x for x in records if x.get('object')=='FIELD']; ls=[x for x in records if x.get('object')=='FIELDLIST']; assert len(fs)==162 and len(ls)==1
 peerfields={x['handle'][-1]:x for x in fs}; assert len(peerfields)==162
 lines=[x.split() for x in local.stdout.splitlines()]; heads=[x for x in lines if x[0]=='LIST']; assert heads==[['LIST','DBD3','C','162']]
 owner_rows=[x for x in lines if x[0]=='OWNER']; owners={int(x[1],16):(int(x[2],16),int(x[3])) for x in owner_rows}
 assert len(owner_rows)==len(owners)==162 and set(owners)==set(peerfields)
 assert all(validated==1 and peerfields[h]['ownerhandle'][-1]==owner for h,(owner,validated) in owners.items())
 members=[int(x[1],16) for x in lines if x[0]=='MEMBER']; typed=[int(x[1],16) for x in lines if x[0]=='TYPED']; rows=[x for x in lines if x[0]=='FIELD']; pub={int(x[1],16):int(x[2]) for x in rows}
 independent=[x[-1] for x in ls[0]['fields']];assert ls[0]['handle'][-1]==0xDBD3 and ls[0]['ownerhandle'][-1]==0xC
 assert len(members)==len(set(members))==len(pub)==len(rows)==162 and members==independent and set(pub)==set(peerfields)==set(members)
 def compare_peers(candidate_fields,candidate_members):
  assert set(candidate_fields)==set(owners)==set(members)
  assert all(validated==1 and candidate_fields[h]['ownerhandle'][-1]==owner for h,(owner,validated) in owners.items())
  assert len(candidate_members)==len(set(candidate_members))==162 and candidate_members==members
 compare_peers(peerfields,independent)
 bad_fields=copy.deepcopy(peerfields);mutated_handle=min(bad_fields);bad_fields[mutated_handle]['ownerhandle'][-1]^=1
 bad_order=list(independent);bad_order[0],bad_order[1]=bad_order[1],bad_order[0]
 bad_duplicate=list(independent);bad_duplicate[0]=bad_duplicate[1]
 for candidate_fields,candidate_members in ((bad_fields,independent),(peerfields,bad_order),(peerfields,bad_duplicate)):
  try:compare_peers(candidate_fields,candidate_members)
  except AssertionError:pass
  else:raise AssertionError('detached peer mutation accepted')
 compare_peers(peerfields,independent)
 assert len(typed)==len(set(typed))==96 and set(typed)=={h for h,v in pub.items() if v==2}
 raw=[h for h,v in pub.items() if v==1]; assert len(raw)==66 and all(v in (1,2) for v in pub.values())
 evaluator=collections.Counter(peerfields[h].get('id') for h in raw); assert evaluator=={'AcObjProp.16.2':38,'AcObjProp':19,'AcSm':9}
 cli=subprocess.run([str(build/'dwg2dxf/dwg2dxf'),str(source),'-y','-v2007',str(target)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,env=env)
 check_loader(cli.stderr)
 assert cli.returncode==1 and 'FIELD/FIELDLIST carriers have no qualified DXF serializer' in cli.stderr and target.read_bytes()==b'P5B_EXISTING_DESTINATION\n'
 owner_paths=['src/intern/dwgreader.cpp','src/drw_objects.cpp','src/drw_objects.h','src/intern/dwgbuffer.cpp','src/libdxfrw.cpp','dwg2dxf/dx_iface.cpp','dwg2dxf/dx_iface.h']
 result={'schema':'libdxfrw-research-receipt-v1','slice':'P5-B.1.s01','status':'SELECTED_AC1021_FIELD_IDENTITY_OWNER_INVENTORY','supportClaimEffect':'none','codecCommit':head,'buildSourceCommit':'e51d654c9ba82e09e690ddc8ea3250408993269c','sourceEquivalentBaselineCommit':base,'sourceTestInputManifestSha256':hashlib.sha256(manifest.encode()).hexdigest(),'buildProvenance':'Fresh Ninja Release shared build in /private/tmp/text-color-identity-fixed-build, configured against e51; production/build/test inputs also match the checked current HEAD. Original configure and build logs retained externally.','sourceSha256':sha(source),'sourceProfile':'AutoCAD 2007 AppInfo 17.0.48.0; AC1021 metric blocks and tables, source attribution from prior receipt','peer':'LibreDWG dwgread 0.14 minJSON; evaluator labels are peer observations, not independently established semantic values','owners':{x:sha(root/x) for x in owner_paths},'ownerRoles':{'src/intern/dwgreader.cpp':'custom-class FIELD/FIELDLIST dispatch, publication and typed/raw fallback','src/drw_objects.cpp':'DRW_Field and DRW_FieldList DWG parsing, bounded body/string streams and handle tails','src/intern/dwgbuffer.cpp':'DWG bit/string-buffer framing','src/libdxfrw.cpp':'DXF processField/processFieldList and writeField/writeFieldList','dwg2dxf/dx_iface.cpp':'adapter field retention and strict output preflight','dwg2dxf/dx_iface.h':'output phase and table-content profile gate'},'result':{'fieldCount':162,'fieldListHandle':'0xDBD3','fieldListOwner':'0xC','orderedUniqueMembers':162,'orderedFieldList':[f'0x{h:X}' for h in members],'typedAndRaw':96,'rawOnly':66,'rawEvaluatorCounts':dict(evaluator),'fieldOwnerAgreementCount':len(owners),'fieldOwnerEvidence':'Every local publication has validated common-link evidence and the same parent handle as the separate LibreDWG decoder; this is not an independent physical-token proof.','rawOnlyIdentities':[{'handle':f'0x{h:X}','ownerHandle':f'0x{owners[h][0]:X}','peerEvaluator':peerfields[h].get('id')} for h in sorted(raw)],'strictCliExit':cli.returncode,'strictCliDiagnostic':'FIELD/FIELDLIST carriers have no qualified DXF serializer','existingDestinationPreserved':True},'artifacts':{str(k):v for k,v in artifacts.items()},'priorReceipts':['docs/research/p5-ac1021-field-cross-source-carrier-inventory-2026-11-17.json','docs/research/p5-ac1021-field-oda-edited-dxf-producer-2026-11-28.json','docs/research/p5-ac1021-metric-field-physical-peer-spans-2026-11-27.json'],'priorReceiptSha256':{x:sha(root/x) for x in ['docs/research/p5-ac1021-field-cross-source-carrier-inventory-2026-11-17.json','docs/research/p5-ac1021-field-oda-edited-dxf-producer-2026-11-28.json','docs/research/p5-ac1021-metric-field-physical-peer-spans-2026-11-27.json']},'priorReceiptsNote':'These historical receipts supply source attribution, edited-source observations and selected frame spans; this verifier does not rerun those producer and physical-span analyses.','probeSha256':sha(root/'tools/research/p5b_field_census/probe.cpp'),'verifierSha256':sha(Path(__file__)),'limits':['The forwarding dx_iface subclass observes FIELD publication and calls the base handler; its dynamic type is not the ordinary CLI type, so this census is not a same-instance output proof.','LibreDWG independently supplies FIELD identities, ordered FIELDLIST membership and evaluator labels; unsupported values and body/string distinctions remain unresolved.','Original producer file stays external; no sample or derived drawing is committed. Existing source attribution and historical ODA edited-source receipts are retained.','The source-sensitive inventory must be rerun or reopened after any relevant production, test or build input changes; this selected profile does not close the producer discriminator, string spans, graph/output or native gates.']}
 result['peerNegativeControls']='Copied peer FIELD owner, FIELDLIST order and FIELDLIST duplicate mutations each rejected by the comparison; unchanged decoded inputs passed again. No physical DWG was modified or reimported.'
 assert ''.join(f'{path} {sha(root/path)}\n' for path in paths)==manifest, 'candidate changed during validation'
 assert sha(source)=='7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1', 'FIELD input changed during validation'
 for path,digest in artifacts.items():assert sha(path)==digest,'artifact changed during validation: '+str(path)
 assert sha(build/'CMakeCache.txt')=='9ae4f4ea4f46e9f262eeb94682f9a0a38e80366fa29b0a7df8abe70a2886c806', 'cache changed during validation'
 result['fixedBuild']={'configuration':'shared ON, Release, -O3 -DNDEBUG','cacheSha256':'9ae4f4ea4f46e9f262eeb94682f9a0a38e80366fa29b0a7df8abe70a2886c806','configureLogSha256':'f9199b5015bd552013c4886a6fdabbf9351813c34ebaaca463df81ad7199c8a8','buildLogSha256':'54f7aea6a968558de7976a9428cba2028b4e084284530ebc768123caec827dd0'}
 result['runtimeLoaderConfirmed']='Probe and ordinary CLI each loaded the exact pinned candidate shared library; dynamic-loader path checked.'
 result['buildSourceCommit']='cd35c5f265c14e30a6e9a811ae997b277171affb + pinned uncommitted source/test changes'
 result['buildProvenance']='Source-bound shared Release build /private/tmp/text-color-identity-fixed-build configured from the pinned candidate checkout; full 791-input manifest, exact two dirty paths, source/test SHA-256 and artifact identities verified.'
 result.pop('sourceEquivalentBaselineCommit',None)
 result['sourceAndTestSha256']={'src/libdxfrw.cpp':'821f98e004cd1ceb0ee58a83e060e3b5b75ff8fe7678a1dc59f1dbf7eac46f01','tests/dwg_entity_table_ref_diagnostic_tests.cpp':'edd67b9d2b2470f2a4577dd466ee70e7baddca1c99a267020d3caccc97894c9a'}
 result['limitationsForRevalidation']='Historical census observations revalidated only against this exact frozen uncommitted candidate; peer/raw/physical/native and output limits in the original receipt continue to apply.'
 out.write_text(json.dumps(result,indent=2)+'\n');print('PASS',out,sha(out))
