#!/usr/bin/env python3
"""Inventory a pinned legacy raster graph and current owners, without output promotion."""
import argparse, copy, hashlib, json, os, re, subprocess, tempfile
from pathlib import Path
import ezdxf

if not __debug__:
    raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--repo',type=Path,required=True);p.add_argument('--samples',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
repo=a.repo.resolve();samples=a.samples.resolve();output=a.output.resolve();output.parent.mkdir(parents=True,exist_ok=True)
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def run(*args,**kw):return subprocess.run([str(x) for x in args],check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,**kw)
def git(*args):return run('git','-C',repo,*args,text=True).stdout.strip()
head=git('rev-parse','HEAD');base='e1d06309d6ccef7abb525aac820ee483a8c51050';inputs=['src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake']
run('git','-C',repo,'diff','--quiet',base,head,'--',*inputs)
assert set(git('diff','--name-only','HEAD','--',*inputs).splitlines())=={'src/libdxfrw.cpp','tests/dwg_entity_table_ref_diagnostic_tests.cpp'}
assert sha(repo/'src/libdxfrw.cpp')=='68c47ac0e265a40c509837ee0c1c3c4a1ed56d809e5793e8892c3c4e0448b4b2' and sha(repo/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')=='ea44a2daa29c2bbf722da6842a35cb4da46085aca6e365cada18f8045cd72c0e'
assert not git('ls-files','--others','--',*inputs),'untracked or ignored relevant inputs'
paths=[x for x in git('ls-tree','-r','--name-only',head).splitlines() if x in ('CMakeLists.txt','libdxfrw_sources.cmake') or x.startswith(('src/','dwg2dxf/','cmake/','tests/'))]
manifest=''.join(f'{x} {sha(repo/x)}\n' for x in paths);assert len(paths)==791 and hashlib.sha256(manifest.encode()).hexdigest()=='80ee6a1c02020428e164d7e007ed3aeddf0d2949f19aaf0d3da0b1a86fe0709d'
buildSource=repo
buildPaths={x.relative_to(buildSource).as_posix() for d in ('src','dwg2dxf','cmake','tests') for x in (buildSource/d).rglob('*') if x.is_file()}|{'CMakeLists.txt','libdxfrw_sources.cmake'}
assert buildPaths==set(paths),'actual build-source file set differs'
assert ''.join(f'{x} {sha(buildSource/x)}\n' for x in paths)==manifest,'actual build-source manifest differs'
cache=Path('/private/tmp/text-appearance-sourcebound-build/CMakeCache.txt')
def check_cache(text, expected_source):
 entries=[line.split('=',1)[1] for line in text.splitlines() if line.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')]
 assert len(entries)==1 and Path(entries[0]).resolve()==expected_source.resolve(),'CMake cache source mismatch'
def check_loader(text, expected_lib):
 loaded=[line.rsplit(' ',1)[-1] for line in text.splitlines() if line.startswith('dyld[') and '/libdxfrw.' in line]
 assert loaded==[str(expected_lib)],'unexpected CLI runtime library: '+repr(loaded)
assert sha(cache)=='036058dc4833f05628bced6a3817e80be5fc99455349db10c56315e0898d7185'
assert sha(cache.parent/'build.ninja')=='031a22dfbf48fc12913781a1a126ca19e91ce30a72fd4b3b0e4aa674b78934c5'
check_cache(cache.read_text(),buildSource)
try:check_cache(cache.read_text(),buildSource/'wrong')
except AssertionError:pass
else:raise AssertionError('cache mismatch accepted')
expected={'sample_AC1014.dwg':'d1ec4519be14ac49ecab5ec024ad951271e00261a1851f623a784a97ba6ede73','sample_AC1015.dwg':'8ffbdc713f5838cbbb1596a8422e2b607e5c9e79921e852cbb5abee4af76ea4e','sample_AC1015_ascii.dxf':'4f7d7f0d3957d4d32c6c43e4c600eea8e90fc0fcb1b36b11256095a9789a923f','sample_AC1015_binary.dxf':'a3b3d56311371355b0fc01c50c2fa8ac741ed87429114fe9fcdfb3d2ad15d535'}
for name,digest in expected.items():assert sha(samples/name)==digest,name
assert run('git','-C',samples.parent,'rev-parse','HEAD',text=True).stdout.strip()=='3a52a52047e84670759c1f9ad3916ec3ce85ff56'
for name,digest in expected.items():
 blob=run('git','-C',samples.parent,'show','HEAD:samples/'+name).stdout
 assert hashlib.sha256(blob).hexdigest()==digest, name
converter=Path('/private/tmp/text-appearance-sourcebound-build/dwg2dxf/dwg2dxf');lib=Path('/private/tmp/text-appearance-sourcebound-build/libdxfrw.3.0.0.dylib');peer=Path('/opt/homebrew/bin/dwgread')
for path,digest in [(converter,'18002375e4216be49d133f4113edeb9967ceeeefe8c5ab167f35d22d7debbfe6'),(lib,'df96b6c953718f5e485ae86a3d7bc44293348c060ecd5a6792bbc29fa2a0247d'),(peer,'536eef295f1dfdc2e63b4f1cd2961905f98c55bbd1fe017ef3574c0f1345f1ff')]:assert sha(path)==digest,path
symbols={'src/drw_entities.cpp':['DRW_Entity::parseDwg(', 'DRW_Image::parseDwg('], 'src/drw_objects.cpp':['DRW_TableEntry::parseDwgImpl(', 'DRW_ImageDef::parseDwg(', 'DRW_ImageDefinitionReactor::parseDwg(', 'DRW_Dictionary::parseDwgImpl('], 'src/intern/dwgreader.cpp':['readDwgEed(', 'dwgReader::parseAttribs(DRW_Entity', 'dwgReader::parseAttribs(DRW_TableEntry', 'dwgReader::readDwgTables(', 'dwgReader::readDwgEntityWithOutput(', 'dwgReader::readDwgObject('], 'dwg2dxf/dx_iface.h':['void addImage('], 'dwg2dxf/dx_iface.cpp':['dx_iface::linkImage(', 'dx_iface::addImageDefinitionReactor(', 'dx_iface::retainRasterDwgSource(', 'dx_iface::retainRasterDwgPublication(', 'dx_iface::finishRasterDwgSources(', 'dx_iface::addUnsupportedObject(', 'dx_iface::hasUnchangedRasterDwgSources(', 'dx_iface::inspectRasterImageEdges(', 'dx_iface::inspectRasterDictionaryOutput(', 'dx_iface::inspectRasterOutput(', 'dx_iface::finalizeRasterOutputProofs('], 'dwg2dxf/dx_raster_dwg_wire.h':['../src/intern/dx_raster_dwg_wire.h'], 'src/intern/dx_raster_dwg_wire.h':['EedToken', 'KnownSoftPointerOwnerBackReference'], 'src/libdxfrw.cpp':['dxfRW::write(DRW_Interface', 'DwgDxfOutputTransaction output', 'dxfRW::writeImage(', 'dxfRW::writeDictionary('], 'src/intern/dwg_dxf_output_transaction.h':['class DwgDxfOutputTransaction', 'bool commit()'], 'src/intern/dwg_dxf_output_transaction.cpp':['DwgDxfOutputTransaction::commit(', 'DwgDxfOutputTransaction::abort('], 'tests/raster_legacy_owner_wire_tests.cpp':['int main()', 'KnownSoftPointerOwnerBackReference'], 'tests/raster_dwg_wire_tests.cpp':['int main()', 'eedLayerEndianConflict']}
owners={}
for path,needles in symbols.items():
 data=(repo/path).read_text(); entries={}
 for needle in needles:
  assert needle in data,(path,needle);entries[needle]=data[:data.index(needle)].count('\n')+1
 owners[path]={'sha256':sha(repo/path),'gitBlob':run('git','hash-object',repo/path,text=True).stdout.strip(),'symbols':entries}
def inspect_peer(parsed,version):
 assert parsed['FILEHEADER']['version']==version
 handles=[x['handle'][-1] for x in parsed['OBJECTS'] if x.get('handle')];assert len(handles)==len(set(handles)),'duplicate peer object handle'
 rows={x['handle'][-1]:x for x in parsed['OBJECTS'] if x.get('handle')};root=rows[0xC];dictionary=rows[0x8C2];definition=rows[0x8C4];reactor=rows[0x8C5];image=rows[0x8C6];layer=rows[0x10]
 assert root['object']=='DICTIONARY' and root['items']['ACAD_IMAGE_DICT'][-1]==0x8C2
 assert dictionary['object']=='DICTIONARY' and dictionary['ownerhandle'][-1]==0xC and len(dictionary['items'])==1
 assert next(iter(dictionary['items'].values()))[-1]==0x8C4 and dictionary['reactors'][0][-1]==0xC
 assert definition['object']=='IMAGEDEF' and definition['ownerhandle']==[12,1,2,0x8C2]
 assert [x[-1] for x in definition['reactors']]==[0x8C2,0x8C5]
 assert reactor['object']=='IMAGEDEF_REACTOR' and reactor['ownerhandle'][-1]==0x8C6
 assert image['entity']=='IMAGE' and image['imagedef'][-1]==0x8C4 and image['imagedefreactor'][-1]==0x8C5
 assert image['layer'][-1]==0x10 and layer['object']=='LAYER' and layer['name']=='0'
 assert all(not x.get('eed') for x in (root,dictionary,definition,reactor,image,layer))
 return {'root':'0xC','dictionary':'0x8C2','dictionaryName':next(iter(dictionary['items'])),'definition':'0x8C4','definitionOwnerToken':definition['ownerhandle'],'definitionReactors':['0x8C2','0x8C5'],'reactor':'0x8C5','reactorOwner':'0x8C6','image':'0x8C6','imageLayer':'0x10','selectedObjectsHaveEed':False}
with tempfile.TemporaryDirectory(prefix='p6a-owner-census-',dir=output.parent) as temp:
 t=Path(temp);graphs=[];outputs=[]
 for version,name in [('AC1014','sample_AC1014.dwg'),('AC1015','sample_AC1015.dwg')]:
  source=samples/name;assert source.read_bytes()[:6].decode()==version; peerjson=t/(version+'.json');run(peer,'-O','JSON','-o',peerjson,source)
  parsed=json.loads(peerjson.read_text()); graph=inspect_peer(parsed,version); graph.update({'version':version,'source':str(source),'sourceSha256':sha(source),'peerJsonSha256':sha(peerjson)});graphs.append(graph)
  controls=[('root target',0xC,lambda o:o['items']['ACAD_IMAGE_DICT'].__setitem__(-1,0x8C3)),('dictionary target',0x8C2,lambda o:next(iter(o['items'].values())).__setitem__(-1,0x8C3)),('definition owner role',0x8C4,lambda o:o['ownerhandle'].__setitem__(0,3)),('reactor owner',0x8C5,lambda o:o['ownerhandle'].__setitem__(-1,0x8C7)),('image definition',0x8C6,lambda o:o['imagedef'].__setitem__(-1,0x8C3)),('image layer',0x8C6,lambda o:o['layer'].__setitem__(-1,0x11)),('unexpected EED',0x8C4,lambda o:o.__setitem__('eed',[{'code':70,'value':1}]))]
  for label,handle,mutation in controls:
   altered=copy.deepcopy(parsed); object_rows={x['handle'][-1]:x for x in altered['OBJECTS'] if x.get('handle')};mutation(object_rows[handle])
   try:inspect_peer(altered,version)
   except AssertionError:pass
   else:raise AssertionError('semantic peer mutation accepted: '+label)
  duplicate=copy.deepcopy(parsed);duplicate['OBJECTS'].append(copy.deepcopy(next(x for x in duplicate['OBJECTS'] if x.get('handle') and x['handle'][-1]==0x8C4)))
  try:inspect_peer(duplicate,version)
  except AssertionError:pass
  else:raise AssertionError('duplicate peer handle accepted')
  assert inspect_peer(parsed,version)['image']=='0x8C6'
  for binary in (False,True):
   out=t/(version+str(binary)+'.dxf');sentinel=b'P6A_SOURCE_INVENTORY_SENTINEL\n';out.write_bytes(sentinel)
   args=[str(converter),str(source),'-y','-v2000']+(['-b'] if binary else [])+[str(out)];env={k:v for k,v in os.environ.items() if not k.startswith('DYLD_')};env['DYLD_PRINT_LIBRARIES']='1';proc=subprocess.run(args,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,env=env)
   check_loader(proc.stderr,lib)
   try:check_loader(proc.stderr,lib.parent/'wrong-libdxfrw.3.0.0.dylib')
   except AssertionError:pass
   else:raise AssertionError('wrong runtime library accepted')
   assert proc.returncode==1 and out.read_bytes()==sentinel and 'IMAGEDEF owner back-reference output behavior is not qualified' in proc.stderr
   outputs.append({'sourceVersion':version,'binary':binary,'exit':proc.returncode,'sentinelPreserved':True,'loaderConfirmed':str(lib),'diagnostic':'DWG IMAGEDEF owner back-reference output behavior is not qualified','stdoutSha256':hashlib.sha256(proc.stdout.encode()).hexdigest(),'stderrSha256':hashlib.sha256(proc.stderr.encode()).hexdigest(),'stderrPidNormalizedSha256':hashlib.sha256(re.sub(r'dyld\[\d+\]', 'dyld[PID]', proc.stderr).encode()).hexdigest(),'logHashScope':'Raw hashes are run-specific; normalized stderr replaces only dyld process IDs. Raw stdout/stderr are not retained after this run; checks assert exit, diagnostic, loaded library and sentinel semantically.'})
 dxf=[]
 for encoding in ('ascii','binary'):
  file=samples/('sample_AC1015_'+encoding+'.dxf');doc=ezdxf.readfile(file);assert doc.dxfversion=='AC1015' and file.read_bytes().startswith(b'AutoCAD Binary DXF\r\n\x1a\x00')==(encoding=='binary')
  nodes={h:doc.entitydb.get(h) for h in ('C','8C2','8C4','8C5','8C6','10')};assert all(nodes.values())
  assert [nodes[h].dxftype() for h in ('C','8C2','8C4','8C5','8C6','10')]==['DICTIONARY','DICTIONARY','IMAGEDEF','IMAGEDEF_REACTOR','IMAGE','LAYER']
  assert nodes['C'].get('ACAD_IMAGE_DICT').dxf.handle=='8C2' and nodes['8C2'].get('image').dxf.handle=='8C4'
  assert nodes['8C2'].dxf.owner=='C' and nodes['8C4'].dxf.owner=='8C2' and nodes['8C5'].dxf.owner=='8C6'
  assert nodes['8C6'].dxf.image_def_handle=='8C4' and nodes['8C6'].dxf.image_def_reactor_handle=='8C5' and nodes['8C6'].dxf.layer=='0' and nodes['10'].dxf.name=='0'
  dxf.append({'encoding':encoding,'path':str(file),'sha256':sha(file),'peer':'ezdxf '+ezdxf.__version__,'matchedSelectedIdentities':True})
 tests=[]
 for name in ('raster_legacy_owner_wire_tests','raster_dwg_wire_tests'):
  source=repo/'tests'/(name+'.cpp');binary=t/name;run('c++','-std=c++17','-Wall','-Wextra','-pedantic','-Werror','-I',repo/'src','-I',repo/'dwg2dxf',source,'-L'+str(lib.parent),'-ldxfrw','-Wl,-rpath,'+str(lib.parent),'-o',binary)
  env={k:v for k,v in os.environ.items() if not k.startswith('DYLD_')};env['DYLD_PRINT_LIBRARIES']='1';proc=run(binary,env=env,text=True);assert str(lib) in proc.stderr
  if name=='raster_dwg_wire_tests':assert 'EED 16 positive, 3873 negative' in proc.stdout
  tests.append({'source':str(source.relative_to(repo)),'sourceSha256':sha(source),'binarySha256':sha(binary),'exit':0,'stdout':proc.stdout.strip(),'loaderConfirmed':str(lib),'scope':'Locally authored vectors, not an independent native producer witness.'})
result={'schema':'libdxfrw-research-receipt-v1','slice':'P6-A.1.s01','status':'SELECTED_R14_R2000_IMAGE_OWNER_INVENTORY_TEXT_APPEARANCE_REBIND','supportClaimEffect':'none','codecCommit':head,'baseCommit':head,'uncommittedPatchSourceSha256':sha(repo/'src/libdxfrw.cpp'),'uncommittedPatchTestSha256':sha(repo/'tests/dwg_entity_table_ref_diagnostic_tests.cpp'),'sourceTestManifestSha256':hashlib.sha256(manifest.encode()).hexdigest(),'sourceTestManifestCount':len(paths),'actualBuildSource':str(buildSource),'actualBuildSourceManifestMatched':True,'cmakeCache':str(cache),'cmakeCacheSha256':sha(cache),'buildNinjaSha256':sha(cache.parent/'build.ninja'),'cmakeSourceMatched':True,'cacheAndLoaderMismatchControls':'Wrong expected source and runtime library rejected by their respective predicates.','codecLibrarySha256':sha(lib),'converterSha256':sha(converter),'libredwgSha256':sha(peer),'sourceRevision':'ACadSharp 3a52a52047e84670759c1f9ad3916ec3ce85ff56 samples; script records AutoCAD SAVEAS LT98/2000, original source and exact producer build unverified.','operations':'Source import, graph census and guarded conversion attempts only; no native create/erase/clone operation.','owners':owners,'ownerRoles':{'entity':'dwgReader entity dispatch calls DRW_Image::parseDwg; common entity parsing handles EED.','objects':'dwgReader object dispatch calls IMAGEDEF, IMAGEDEF_REACTOR and dictionary parsers with common table parsing.','eed':'readDwgEed reads chunks; dwgReader::parseAttribs resolves pending APPID and LAYER names. The raster wire observer separately retains token and byte-order evidence.','adapter':'linkImage, addImageDefinitionReactor and raw/publication capture retain source; unchanged-source and raster inspectors/finalizer guard the staged graph.','transaction':'dxfRW::write uses DwgDxfOutputTransaction; commit/abort govern atomic output, while writeImage and writeDictionary emit selected graph records.'},'verifierSha256':sha(Path(__file__)),'dwgPeerGraphs':graphs,'peerSemanticMutationControls':'Seven in-memory target/IMAGEDEF owner role/EED mutations and one duplicate-handle mutation per source reject; unchanged retry passes. Not mutated physical DWG.','dxfPeerGraphs':dxf,'strictRefusals':outputs,'strictRefusalLogRetention':'Only raw and PID-normalized hashes are retained, not per-case stdout/stderr. Raw hashes are run-specific; normalized stderr changes only dyld[digits] to dyld[PID] and can still vary with other output. Each rerun verifies exit, diagnostic, runtime library and sentinel semantically.', 'wireControls':tests,'priorEvidence':{x:sha(repo/x) for x in ['docs/research/p6-r14-imagedef-relative-owner-wire-2026-11-21.json','docs/research/p6-r2000-imagedef-relative-owner-wire-2026-11-21.json','tools/research/P6A_IMAGEDEF_WITNESS_README.md','tools/research/OBJECTARX_HOST_PROFILE_INTAKE.md']},'limits':['LibreDWG reports no EED on the six selected records; this is not physical proof for the drawing. APPID/LAYER EED behavior is represented by separate generated wire controls and code ownership only.','The paired DXF comparisons do not check dictionary or IMAGEDEF reactor lists; reactor-list observations here are from the DWG peer only.', 'Only the IMAGEDEF owner token role is checked; other DWG links are checked for resolved targets, not token roles. Generated wire and DXF controls do not establish the other DWG roles.', 'Independent peer decoders agree on selected record values; this is not an independent physical-bit decode, native producer operation or general graph closure.','Observed IMAGEDEF owner is relative soft role C despite the cited ODA hard-owner description; do not reclassify the token or infer native semantics.','Original AC1014/AC1015 samples have unrelated parse failures and remain refused in strict conversion.','The user-confirmed remote ObjectARX host has not been profiled, and the witness packet has not run against AutoCAD. Native create/setAt/reopen/remove/erase/clone/WBLOCK, unresolved byte-order, strict output and parent exits remain open.','No fixture or generated output is committed. Source-sensitive evidence must be rebound or reopened after source/build/test input changes.']}
output.write_text(json.dumps(result,indent=2)+'\n');print('PASS',output,sha(output))
