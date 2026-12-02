#!/usr/bin/env python3
"""Inspect selected AC1032 TABLECONTENT owner graphs; no output equivalence claim."""
import argparse, copy, hashlib, importlib.util, json, os, subprocess, tempfile
from pathlib import Path
if not __debug__: raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--codec-repo',type=Path,required=True);p.add_argument('--dwg',type=Path,required=True);p.add_argument('--dxf',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
a=p.parse_args();root=a.codec_repo.resolve();dwg=a.dwg.resolve();dxf=a.dxf.resolve();out=a.output.resolve();out.parent.mkdir(parents=True,exist_ok=True)
sha=lambda x:hashlib.sha256(Path(x).read_bytes()).hexdigest()
def run(*args,**kw):return subprocess.run([str(x) for x in args],check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,**kw)
def git(*args):return run('git','-C',root,*args,text=True).stdout.strip()
head=git('rev-parse','HEAD');base='0d3430fb593c72b05a63773fffaad83b8cb552d8';paths=['src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake']
assert head=='cd35c5f265c14e30a6e9a811ae997b277171affb', 'unexpected candidate parent'
changed=set(git('diff','--name-only','HEAD','--','src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake').splitlines())
assert changed=={'src/libdxfrw.cpp','tests/dwg_entity_table_ref_diagnostic_tests.cpp'},changed
assert sha(root/'src/libdxfrw.cpp')=='821f98e004cd1ceb0ee58a83e060e3b5b75ff8fe7678a1dc59f1dbf7eac46f01' and sha(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')=='edd67b9d2b2470f2a4577dd466ee70e7baddca1c99a267020d3caccc97894c9a'
run('git','-C',root,'diff','--quiet','HEAD','--','tools/research/p5b_field_census','tools/research/p6c_2025_identity','tools/research/p6_ac1032_table_roundtrip_owner_probe.py')
assert not git('ls-files','--others','--',*paths),'Untracked or ignored build input'
files=git('ls-tree','-r','--name-only',head).splitlines();fixed={'CMakeLists.txt','libdxfrw_sources.cmake'}
files=[x for x in files if x in fixed or x.startswith(('src/','dwg2dxf/','cmake/','tests/'))]
def manifest_at(tree, overrides=None):
 overrides=overrides or {}
 return ''.join(f'{x} {sha(overrides.get(x,tree/x))}\n' for x in files)
def require_manifest(tree,expected,overrides=None):
 assert manifest_at(tree,overrides)==expected, 'Source tree differs from retained input manifest'
manifest=manifest_at(root);assert len(files)==791 and manifest==Path('/private/tmp/text-color-791-manifest.txt').read_text()
assert sha(dwg)=='0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528' and dwg.read_bytes()[:6]==b'AC1032'
assert sha(dxf)=='c2934f616ecd7097e773b85e5d6e0548d21ccc635abcc8e7276f7d4a585a7ae2'
b=Path('/private/tmp/text-color-identity-fixed-build');obj=b/'dwg2dxf/CMakeFiles/dwg2dxf.dir';cache=(b/'CMakeCache.txt').read_text();build_source=root;assert [v.split('=',1)[1] for v in cache.splitlines() if v.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')]==[str(build_source)], 'build source cache mismatch'
assert 'BUILD_SHARED_LIBS:UNINITIALIZED=ON' in cache and 'CMAKE_BUILD_TYPE:STRING=Release' in cache and 'CMAKE_CXX_FLAGS_RELEASE:STRING=-O3 -DNDEBUG' in cache and 'LIBDXFRW_BUILD_DWG2DXF:BOOL=ON' in cache
assert sha(b/'CMakeCache.txt')=='9ae4f4ea4f46e9f262eeb94682f9a0a38e80366fa29b0a7df8abe70a2886c806', 'unexpected cache hash'
assert build_source==root
assert not run('git','-C',build_source,'ls-files','--others','--',*paths,text=True).stdout.strip(), 'Untracked or ignored build-source input'
require_manifest(build_source,manifest)
artifacts={obj/'dx_iface.cpp.o':'ae425092ceb9bce7e2dfc98d1d25e1d48fba7b17059fdbe27b5f34b489eca7eb',obj/'dx_batch_output_names.cpp.o':'071aa5b2bc37c740f31ae1c58b3d3054148c998510a414e330c57572ba2a0869',b/'libdxfrw.3.0.0.dylib':'2f2b530eb820749a3850e300901b6d8fcf00af96dc0574581da59f49e20f1c6d',b/'dwg2dxf/dwg2dxf':'3760a3a4af856d11f907049d4fc48e7cd7d188735307c54f0288777a253090fa',Path('/opt/homebrew/bin/dwgread'):'536eef295f1dfdc2e63b4f1cd2961905f98c55bbd1fe017ef3574c0f1345f1ff'}
for path,digest in artifacts.items():assert sha(path)==digest,str(path)
env=os.environ.copy();env['DYLD_PRINT_LIBRARIES']='1'
def check_loader(stderr):
 loaded=[line.rsplit(' ',1)[-1] for line in stderr.splitlines() if line.startswith('dyld[') and '/libdxfrw.' in line]
 assert loaded==[str(b/'libdxfrw.3.0.0.dylib')],loaded

prior=root/'tools/research/p6_ac1032_table_roundtrip_owner_probe.py'; spec=importlib.util.spec_from_file_location('p6c_old_dxf',prior);mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
def check_dxf(rows):
 def find(kind,h):
  matches=[r for r in rows if h in [v for c,v in mod.outer(r) if c==5 or (c==105 and r[0]==(0,'DIMSTYLE'))]]
  assert len(matches)==1 and matches[0][0]==(0,kind),(kind,h)
  assert [v for c,v in mod.outer(matches[0]) if c==5]==[h],(kind,h,'identity count')
  return matches[0]
 table=find('ACAD_TABLE','A35');mark=table.index((102,'{ACAD_XDICTIONARY'));assert table[mark+1:mark+3]==[(360,'12D9'),(102,'}')]
 dic=mod.outer(find('DICTIONARY','12D9'));assert [v for c,v in dic if c==330]==['A35'];i=dic.index((3,'ACAD_XREC_ROUNDTRIP'));assert dic[i+1]==(360,'12DA')
 xrec=mod.outer(find('XRECORD','12DA'));assert [v for c,v in xrec if c==330]==['12D9'];i=xrec.index((102,'ACAD_ROUNDTRIP_2008_TABLE_ENTITY'));assert xrec[i+1]==(360,'12D7');assert [v for c,v in xrec if c==361]==['12D8']
 for kind,h in [('TABLECONTENT','12D7'),('TABLEGEOMETRY','12D8')]:
  owners=[v for c,v in mod.outer(find(kind,h)) if c==330];assert owners and owners[0]=='12DA'
 assert [v for c,v in mod.outer(table) if c==8]==['0']
 return 'A35 -> 12D9 -> 12DA -> 12D7 (geometry 12D8)'
def check_peer(data):
 rows=data['OBJECTS'];objects={x['handle'][-1]:x for x in rows if isinstance(x.get('handle'),list)}
 assert len(objects)==sum(isinstance(x.get('handle'),list) for x in rows)
 t,d,x,c,g=[objects[h] for h in [0xA35,0xE61,0xE62,0xE5F,0xE60]]
 assert t['entity']=='TABLE' and t['xdicobjhandle'][-1]==0xE61 and t['layer'][-1]==0x10 and objects[0x10]['name']=='0'
 assert d['object']=='DICTIONARY' and d['ownerhandle'][-1]==0xA35 and d['items']['ACAD_XREC_ROUNDTRIP'][-1]==0xE62
 assert x['object']=='XRECORD' and x['ownerhandle'][-1]==0xE61 and [v for k,v in x['xdata'] if k==360]==[0xE5F] and [v for k,v in x['xdata'] if k==361]==[0xE60]
 marker=[102,'ACAD_ROUNDTRIP_2008_TABLE_ENTITY']; assert x['xdata'].count(marker)==1
 at=x['xdata'].index(marker); assert x['xdata'][at+1]==[360,0xE5F]
 assert c['object']=='UNKNOWN_OBJ' and c['ownerhandle'][-1]==0xE62 and c['type']==524
 assert g['object']=='TABLEGEOMETRY' and g['ownerhandle'][-1]==0xE62
 return 'A35 -> E61 -> E62 -> E5F (geometry E60)'
with tempfile.TemporaryDirectory(prefix='p6c-identity-',dir=out.parent) as td:
 tmp=Path(td);probe=tmp/'probe';peer=tmp/'peer.json';target=tmp/'target.dxf';target.write_bytes(b'P6C_PRIOR_DESTINATION\n')
 changed=tmp/'stale-drf-base.h';original=(build_source/'src/drw_base.h').read_bytes();changed.write_bytes(original+b'\n')
 try:require_manifest(build_source,manifest,{'src/drw_base.h':changed})
 except AssertionError:pass
 else:raise AssertionError('stale build-source substitution accepted')
 require_manifest(build_source,manifest)
 run('c++','-std=c++17','-Wall','-Wextra','-pedantic','-Werror','-I',root/'src','-I',root/'dwg2dxf',root/'tools/research/p6c_2025_identity/probe.cpp',obj/'dx_iface.cpp.o',obj/'dx_batch_output_names.cpp.o','-L'+str(b),'-ldxfrw','-Wl,-rpath,'+str(b),'-o',probe)
 local=run(probe,dwg,text=True,env=env);check_loader(local.stderr);assert 'AC1032_TABLE_LOCAL_GRAPH=PASS' in local.stdout and 'negative=7 retry=pass' in local.stdout
 run('/opt/homebrew/bin/dwgread','-O','minJSON','-o',peer,dwg);data=json.loads(peer.read_text());peer_result=check_peer(data)
 for handle,field in [(0xA35,'xdicobjhandle'),(0xE61,'ownerhandle'),(0xE62,'ownerhandle'),(0xE5F,'ownerhandle'),(0xE60,'ownerhandle')]:
  altered=copy.deepcopy(data);o=next(o for o in altered['OBJECTS'] if isinstance(o.get('handle'),list) and o['handle'][-1]==handle);o[field][-1]^=1
  try:check_peer(altered)
  except AssertionError:pass
  else:raise AssertionError('peer mutation accepted')
 for case in ('missing','misplaced'):
  altered=copy.deepcopy(data);x=next(o for o in altered['OBJECTS'] if isinstance(o.get('handle'),list) and o['handle'][-1]==0xE62)
  marker=[102,'ACAD_ROUNDTRIP_2008_TABLE_ENTITY'];at=x['xdata'].index(marker)
  if case=='missing':x['xdata'].pop(at)
  else:x['xdata'][at],x['xdata'][at+1]=x['xdata'][at+1],x['xdata'][at]
  try:check_peer(altered)
  except AssertionError:pass
  else:raise AssertionError('peer marker mutation accepted')
 assert check_peer(data)==peer_result
 rows=mod.records(dxf.read_bytes());dx_result=check_dxf(rows)
 for kind,handle,old,new in [('DICTIONARY','12D9',(360,'12DA'),(360,'FF')),('XRECORD','12DA',(360,'12D7'),(360,'FF')),('TABLECONTENT','12D7',(330,'12DA'),(330,'FF'))]:
  altered=copy.deepcopy(rows);r=next(r for r in altered if r[0]==(0,kind) and mod.identity(r)==handle);r[r.index(old)]=new
  try:check_dxf(altered)
  except (AssertionError,ValueError):pass
  else:raise AssertionError('DXF mutation accepted')
 altered=copy.deepcopy(rows);duplicate=copy.deepcopy(next(r for r in altered if r[0]==(0,'TABLECONTENT') and mod.identity(r)=='12D7'));duplicate[0]=(0,'XRECORD');altered.append(duplicate)
 try:check_dxf(altered)
 except (AssertionError,ValueError):pass
 else:raise AssertionError('cross-type duplicate DXF handle accepted')
 assert check_dxf(rows)==dx_result
 cli=subprocess.run([str(b/'dwg2dxf/dwg2dxf'),str(dwg),'-y','-v2018',str(target)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,env=env)
 check_loader(cli.stderr)
 assert cli.returncode==1 and 'standalone DWG OBJECTCONTEXTDATA has no qualified replay path' in cli.stderr and target.read_bytes()==b'P6C_PRIOR_DESTINATION\n'
 owners=['src/intern/dwgreader.cpp','src/drw_objects.cpp','src/drw_entities.cpp','src/libdxfrw.cpp','dwg2dxf/dx_iface.cpp','dwg2dxf/dx_iface.h']
 result={'schema':'libdxfrw-research-receipt-v1','slice':'P6-C.1.s01','status':'SELECTED_AC1032_DWG_TABLECONTENT_OWNER_CHAIN','supportClaimEffect':'none','codecCommit':head,'sourceTestManifestSha256':hashlib.sha256(manifest.encode()).hexdigest(),'buildSourceCommit':'e51d654c9ba82e09e690ddc8ea3250408993269c','buildProvenance':'Fresh Ninja Release shared build in /private/tmp/text-color-identity-fixed-build. Its actual cached source checkout is clean for relevant inputs and all 791 actual source/test files match the pinned HEAD and retained manifest at this replay.','buildSourceRoot':str(build_source),'buildSourceManifestSha256':hashlib.sha256(manifest_at(build_source).encode()).hexdigest(),'buildSourceNegative':'The manifest verifier rejects a temporary substitute for src/drw_base.h with one appended byte and accepts the unchanged real build-source tree again; the real source was not modified.','dwgSha256':sha(dwg),'pairedDxfSha256':sha(dxf),'producerAttribution':'External ACadSharp sample attributed to AutoCAD 2025 by prior corpus metadata; original API/cell state unavailable.','sourceOwners':{p:sha(root/p) for p in owners},'sourceGraph':peer_result,'sourceEvidence':'Current libdxfrw callback snapshot and independent LibreDWG minJSON agree on the TABLE, dictionary, XRECORD, source TABLECONTENT and source TABLEGEOMETRY owner chain. The selected TABLECONTENT remains raw; LibreDWG calls its body UNKNOWN_OBJ.','pairedDxfGraph':dx_result,'pairedDxfEvidence':'Independent physical group-code walk validates this graph on the external DXF. Matching A35 and layer 0 across files are observations, not proof that the two TABLECONTENT handles are identical across the producer save sequence.','sourceControls':'Seven mutations to copied in-memory local callback snapshots and five owner mutations and two missing/misplaced marker mutations to copied decoded peer JSON graphs are rejected by their local predicates; the unchanged in-memory original passes again. No physical DWG, parser import, reader error, export, reimport or corrected output is exercised by these mutations.','dxfControls':'Three edge mutations and one cross-type duplicate-handle mutation to copied parsed DXF group lists are rejected by the local graph predicate; the unchanged in-memory original passes again. No physical DXF file or consumer retry is exercised.','actualCli':'Strict conversion refuses earlier at the OBJECTCONTEXTDATA gate and preserves the existing destination. This is not evidence that FIELD/TABLECONTENT output was reached.','artifacts':{str(k):v for k,v in artifacts.items()},'probeSha256':sha(root/'tools/research/p6c_2025_identity/probe.cpp'),'dxfWalkerSha256':sha(prior),'verifierSha256':sha(Path(__file__)),'historicalReceipts':['docs/research/p6-ac1032-dwg-rs-tablecontent-two-source-peer-2026-11-28.json','docs/research/p6-ac1032-table-dwg-handle-graph-peer-2026-11-28.json','docs/research/p6-ac1032-tablecontent-raw-only-shell-recovery-2026-11-07.json'],'limits':['The cross-file A35 match is a bounded graph correlation, not a source-to-output identity proof. The sample save script performs multiple back-saves before DXF; original producer API state is absent.','The independent peer identifies TABLECONTENT as UNKNOWN_OBJ; local class publication supplies AcDbTableContent. Selected decoded owner identities are not independent physical-token, role, width or CRC proof.','ODA string-stream versus observed body-byte-count discrepancy, complete reference graph, staged output and native cell semantics remain open. No third-party files are committed.','Any changed production, build or test input requires exact-source revalidation or reopening before reusing this evidence.']}
 require_manifest(root,manifest)
 assert sha(dwg)=='0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528' and sha(dxf)=='c2934f616ecd7097e773b85e5d6e0548d21ccc635abcc8e7276f7d4a585a7ae2', 'TABLECONTENT input changed during validation'
 for path,digest in artifacts.items():assert sha(path)==digest,'artifact changed during validation: '+str(path)
 assert sha(b/'CMakeCache.txt')=='9ae4f4ea4f46e9f262eeb94682f9a0a38e80366fa29b0a7df8abe70a2886c806', 'cache changed during validation'
 result['fixedBuild']={'configuration':'shared ON, Release, -O3 -DNDEBUG','cacheSha256':'9ae4f4ea4f46e9f262eeb94682f9a0a38e80366fa29b0a7df8abe70a2886c806','configureLogSha256':'f9199b5015bd552013c4886a6fdabbf9351813c34ebaaca463df81ad7199c8a8','buildLogSha256':'54f7aea6a968558de7976a9428cba2028b4e084284530ebc768123caec827dd0'}
 result['runtimeLoaderConfirmed']='Probe and ordinary CLI each loaded the exact pinned candidate shared library; dynamic-loader path checked.'
 result['buildSourceCommit']='cd35c5f265c14e30a6e9a811ae997b277171affb + pinned uncommitted source/test changes'
 result['buildProvenance']='Source-bound shared Release build /private/tmp/text-color-identity-fixed-build configured from the pinned candidate checkout; full 791-input manifest, exact two dirty paths, source/test SHA-256 and artifact identities verified.'
 result.pop('sourceEquivalentBaselineCommit',None)
 result['sourceAndTestSha256']={'src/libdxfrw.cpp':'821f98e004cd1ceb0ee58a83e060e3b5b75ff8fe7678a1dc59f1dbf7eac46f01','tests/dwg_entity_table_ref_diagnostic_tests.cpp':'edd67b9d2b2470f2a4577dd466ee70e7baddca1c99a267020d3caccc97894c9a'}
 result['limitationsForRevalidation']='Historical census observations revalidated only against this exact frozen uncommitted candidate; peer/raw/physical/native and output limits in the original receipt continue to apply.'
 out.write_text(json.dumps(result,indent=2)+'\n');print('PASS',out,sha(out))
