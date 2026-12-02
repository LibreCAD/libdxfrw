#!/usr/bin/env python3
"""Pin selected local codec, LibreCAD, LibreCAD_3 and FreeCAD inputs.

This is a source/configuration inventory, not a build, native or parity claim.
"""
import argparse
import hashlib
import json
import pathlib
import subprocess
import tarfile
import tempfile

if not __debug__:
    raise SystemExit('Run without Python optimization; checks require assertions')
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--codec-repo',required=True,type=pathlib.Path)
parser.add_argument('--librecad-archive',required=True,type=pathlib.Path)
parser.add_argument('--integration-commit',required=True,help='Actual integration parent commit to compare against the pinned input snapshot')
parser.add_argument('--librecad3-repo',required=True,type=pathlib.Path)
parser.add_argument('--output',required=True,type=pathlib.Path)
args=parser.parse_args();codec=args.codec_repo.resolve();lc=args.librecad_archive.resolve();lc3=args.librecad3_repo.resolve();output=args.output.resolve();output.parent.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
cmd=lambda *a:subprocess.check_output(a,text=True).strip()
codec_commit='aa509c24b02b89a52eee8b15a30d231e498673b6';build_commit='0d3430fb593c72b05a63773fffaad83b8cb552d8'
lc_commit='4544d679e6e027da37da05aabf9e1a34fed95e53';lc_tree='3855110fd0ebd30f51b9d8d3adc5f30d3d4033a4'
lc3_commit='9162c85325fe548df8ceec0b32b1a202c5a78ce5';lc3_tree='92c79067f11309f5065a0bfed659dcb848705c65';gitlink='d68fb1ed937ad2a74a54f6208277ec10a1b031b0'
assert cmd('git','-C',str(codec),'rev-parse',codec_commit)==codec_commit
integration_commit=cmd('git','-C',str(codec),'rev-parse',args.integration_commit+'^{commit}')
assert integration_commit==cmd('git','-C',str(codec),'rev-parse','HEAD^{commit}'), 'Integration parent must be the actual codec checkout HEAD.'
input_paths=['src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake']
assert set(cmd('git','-C',str(codec),'diff','--name-status',codec_commit,integration_commit,'--',*input_paths).splitlines())=={'M\tsrc/libdxfrw.cpp','M\ttests/dwg_entity_table_ref_diagnostic_tests.cpp'}, 'Unexpected committed source/test changes relative to aa509.'
assert set(cmd('git','-C',str(codec),'diff','--name-only','HEAD','--',*input_paths).splitlines())=={'src/libdxfrw.cpp','tests/dwg_entity_table_ref_diagnostic_tests.cpp'}
assert sha(codec/'src/libdxfrw.cpp')=='68c47ac0e265a40c509837ee0c1c3c4a1ed56d809e5793e8892c3c4e0448b4b2'
assert sha(codec/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')=='ea44a2daa29c2bbf722da6842a35cb4da46085aca6e365cada18f8045cd72c0e'
assert not cmd('git','-C',str(codec),'ls-files','--others','--',*input_paths), 'Codec checkout has untracked or ignored production, build or test inputs.'
assert subprocess.run(['git','-C',str(codec),'diff','--quiet',build_commit,codec_commit,'--','src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake']).returncode==0
tracked=subprocess.check_output(['git','-C',str(codec),'ls-tree','-r','--name-only',codec_commit],text=True).splitlines();fixed={'CMakeLists.txt','libdxfrw_sources.cmake'}
groups={'270':[p for p in tracked if p in fixed or p.startswith(('src/','dwg2dxf/','cmake/'))],'791':[p for p in tracked if p in fixed or p.startswith(('src/','dwg2dxf/','tests/','cmake/'))]}
with tempfile.TemporaryDirectory(prefix='four-provider-codec-',dir=output.parent) as temp:
 root=pathlib.Path(temp);proc=subprocess.Popen(['git','-C',str(codec),'archive',codec_commit],stdout=subprocess.PIPE)
 with tarfile.open(fileobj=proc.stdout,mode='r|') as tar:tar.extractall(root,filter='data')
 assert proc.wait()==0
 codec_manifests={}
 for key,files in groups.items():
  assert len(files)==int(key)
  actual=''.join(f'{p} {sha(root/p)}\n' for p in files);retained=pathlib.Path('/private/tmp/lineweight-current-provider/'+key+'-manifest.txt')
  assert actual==retained.read_text();candidate=''.join(f'{p} {sha(codec/p)}\n' for p in files);expected={'270':'8f3835718b60004000f72ca902f505866c8a29845ff28e7426b423a595cc1136','791':'80ee6a1c02020428e164d7e007ed3aeddf0d2949f19aaf0d3da0b1a86fe0709d'};assert hashlib.sha256(candidate.encode()).hexdigest()==expected[key];codec_manifests[key]={'count':len(files),'historicalSha256':hashlib.sha256(actual.encode()).hexdigest(),'historicalRetained':str(retained),'candidateSha256':expected[key]}
 source_tree=cmd('git','-C',str(codec),'rev-parse',codec_commit+':src');gitlink_src_tree=cmd('git','-C',str(codec),'rev-parse',gitlink+':src')
 assert source_tree!=gitlink_src_tree
 lc_files=sorted(p for p in lc.rglob('*') if p.is_file() and not p.is_symlink());links=sorted(p.relative_to(lc).as_posix() for p in lc.rglob('*') if p.is_symlink())
 assert len(lc_files)==6055 and not links
 lc_manifest=''.join(f'{p.relative_to(lc).as_posix()} {sha(p)}\n' for p in lc_files);lc_digest=hashlib.sha256(lc_manifest.encode()).hexdigest();assert lc_digest=='b035ee77179f518617a3858da7700cdfa86d4d962de17a960923abc1cd08ded9'
 lc_modes=''.join(f'{p.relative_to(lc).as_posix()} {"100755" if p.stat().st_mode&0o111 else "100644"} {sha(p)}\n' for p in lc_files)
 lc_mode_digest=hashlib.sha256(lc_modes.encode()).hexdigest();assert lc_mode_digest=='8df73f80129974adbccdd68c7a105a5439efdf042432b61865dac7f11f037d53'
 old=json.loads((root/'docs/research/r61-filter-provider-inventory-2026-12-01.json').read_text());lc_owners={}
 for path,expected in old['files'].items():
  file=lc/path;assert sha(file)==expected['sha256'],path
  blob=cmd('git','hash-object',str(file));assert blob==expected['gitBlob'],path
  lc_owners[path]={'sha256':sha(file),'gitBlob':blob}
 assert len(lc_owners)==7
 assert cmd('git','-C',str(lc3),'rev-parse',lc3_commit+'^{tree}')==lc3_tree
 assert cmd('git','-C',str(lc3),'rev-parse','refs/remotes/origin/master')==lc3_commit
 assert cmd('git','-C',str(lc3),'rev-parse',lc3_commit+':third_party/libdxfrw')==gitlink
 assert subprocess.run(['git','-C',str(codec),'merge-base','--is-ancestor',gitlink,codec_commit]).returncode==0
 lc3_expected={'CMakeLists.txt':('aac89959708fe58dbef991e1413d8e34e9859d1f','4649ba55b5233392d911629c746dd61f51b4d3289724bdb3f8a37729f1a6b35a'),
 'persistence/CMakeLists.txt':('5b55c66eab63cf48a85ee01041f68dfa5996aeea','316c2f609d1c9cd412524ee9fb2245b9d620eea9de821630e423f39be2048cd2'),
 'persistence/libdxfrw/dxfimpl.cpp':('bb5be54ea6e7d90b1a1f4eee2d736a00c4d30efc','e2d7ad29e5eac55abc7b6de50be16d6408b0676c9c8a402575aee1fe4aae1b5c'),
 'persistence/libdxfrw/dxfimpl.h':('0ef8c52bf0a8610d3d4b31fc6cd3aff1eada9794','745340ceea276635d9229188dfb1e549f018cfba747ed211708269cfc4f536fc'),
 '.gitmodules':('53a437783b4bcc9679fa23efca8ea4f7516f8e16','b7fd2aaf4beeb179a6b46fc23d242c7feabea987d4c38e3629ce60d0e4ae0607')}
 lc3_files={};lc3_text={}
 for path,(blob,digest) in lc3_expected.items():
  raw=subprocess.check_output(['git','-C',str(lc3),'show',lc3_commit+':'+path]);assert hashlib.sha256(raw).hexdigest()==digest,path
  assert cmd('git','-C',str(lc3),'rev-parse',lc3_commit+':'+path)==blob,path
  lc3_files[path]={'gitBlob':blob,'sha256':digest};lc3_text[path]=raw.decode()
 assert 'option(WITH_PERSISTENCE "Build dxf/dwg support" ON)' in lc3_text['CMakeLists.txt']
 assert 'option(WITH_DWG_IMPORT "Read DWG files through libdxfrw (experimental)" OFF)' in lc3_text['CMakeLists.txt']
 assert 'add_subdirectory("third_party/libdxfrw")' in lc3_text['CMakeLists.txt']
 assert 'PRIVATE libdxfrw::libdxfrw' in lc3_text['persistence/CMakeLists.txt']
 free=json.loads((root/'docs/research/p8d5-freecad-importer-input-inventory-2026-12-01.json').read_text())['freecad']
 assert free['sourceCommit']=='477a7041803823a1fcae528133cb07ee5533b1b2' and len(free['patchSha256'])==free['patchCount']==67
 for n,d in free['patchSha256'].items():assert sha(root/'docs/patches'/n)==d,n
 paths={'FreeCADCmd':'/private/tmp/freecad-477a704-headless-build-20261127/bin/FreeCADCmd',
        'loadedImport':'/private/tmp/freecad-solid-strict-20261130/Import.so',
        'unusedHeadlessDefaultImport':'/private/tmp/freecad-477a704-headless-build-20261127/Mod/Import/Import.so',
        'importDWG':'/private/tmp/freecad-angle-apply-20261129/src/Mod/Draft/importDWG.py',
        'importDXF':'/private/tmp/freecad-angle-apply-20261129/src/Mod/Draft/importDXF.py',
        'workflowLog':'/private/tmp/lineweight-current-provider/workflow.log',
        'installedCodec':'/private/tmp/lineweight-current-provider/install/lib/libdxfrw.3.0.0.dylib',
        'installedConverter':'/private/tmp/lineweight-current-provider/install/bin/dwg2dxf',
        'bundledConsumer':'/private/tmp/librecad-pr106-provider.8fVF3w/lc-bundled-build/librecad_dxf_fast_tests',
        'installedConsumer':'/private/tmp/c5-line-color-name-901/lc-system-build/librecad_system_codec_tests'}
 hashes={k:{'path':v,'sha256':sha(v)} for k,v in paths.items()}
 assert hashes['FreeCADCmd']['sha256']==free['actualFreeCADCmdSha256']
 assert hashes['loadedImport']['sha256']==free['actualImportModuleSha256']
 assert hashes['importDWG']['sha256']==free['actualDraftImportDwgSha256'] and hashes['importDXF']['sha256']==free['actualDraftImportDxfSha256']
 log=pathlib.Path(paths['workflowLog']).read_text();assert 'FREECAD_CANDIDATE_MODULES: '+paths['loadedImport'] in log and paths['importDWG'] in log and paths['importDXF'] in log
 prior=json.loads((root/'docs/research/p8-lineweight-current-provider-2026-12-02.json').read_text())
 assert prior['consumer']['commit']==lc_commit and prior['consumer']['tree']==lc_tree
 assert prior['consumer']['library']['sha256']==hashes['installedCodec']['sha256']
 assert prior['consumer']['bundledBinary']['sha256']==hashes['bundledConsumer']['sha256'] and prior['consumer']['systemBinary']['sha256']==hashes['installedConsumer']['sha256']
 header1=pathlib.Path('/private/tmp/lineweight-current-provider/headers-manifest.txt');header2=pathlib.Path('/private/tmp/c5-line-color-name-901/installed-headers-manifest.txt');assert header1.read_bytes()==header2.read_bytes() and len(header1.read_text().splitlines())==17
 for line in header1.read_text().splitlines():
  name,digest=line.rsplit(' ',1)
  assert sha(pathlib.Path('/private/tmp/lineweight-current-provider/install/include')/name)==digest,name
  assert sha(pathlib.Path('/private/tmp/c5-line-color-name-901/install/include')/name)==digest,name
 caches={'bundled':'/private/tmp/librecad-pr106-provider.8fVF3w/lc-bundled-build/CMakeCache.txt','system':'/private/tmp/c5-line-color-name-901/lc-system-build/CMakeCache.txt','codec':'/private/tmp/lineweight-current-provider/build/CMakeCache.txt'}
 def cmake_values(file,keys):
  lines=pathlib.Path(file).read_text().splitlines();out={}
  for k in keys:
   found=[line.split('=',1)[1] for line in lines if line.startswith(k+':')];assert len(found)==1,(file,k);out[k]=found[0]
  return out
 common=['CMAKE_BUILD_TYPE','CMAKE_CXX_FLAGS_RELEASE','LIBRECAD_USE_SYSTEM_LIBDXFRW']
 config={k:cmake_values(v,common if k!='codec' else ['CMAKE_BUILD_TYPE','BUILD_SHARED_LIBS','LIBDXFRW_BUILD_TESTS','LIBDXFRW_BUILD_DWG2DXF']) for k,v in caches.items()}
 assert all(cmake_values(caches[k],['CMAKE_HOME_DIRECTORY'])['CMAKE_HOME_DIRECTORY']==str(lc) for k in ('bundled','system'))
 assert config['bundled']['LIBRECAD_USE_SYSTEM_LIBDXFRW']=='OFF' and config['system']['LIBRECAD_USE_SYSTEM_LIBDXFRW']=='ON'
 assert config['codec']['BUILD_SHARED_LIBS']=='ON' and config['codec']['LIBDXFRW_BUILD_TESTS']=='OFF'
 receipt={'schema':'libdxfrw-research-receipt-v1','date':'2026-12-02','slice':'C0.1.remaining-after-raster-wire.s01','status':'SELECTED_FOUR_PROVIDER_INPUT_INVENTORY','supportClaimEffect':'none',
 'codec':{'commit':codec_commit,'tree':cmd('git','-C',str(codec),'rev-parse',codec_commit+'^{tree}'),'srcTree':source_tree,'integrationParentCommit':integration_commit,'integrationParentDiff':'Committed parent differs from pinned aa509 only in the two named source/test files; the candidate worktree has another bounded change to those same SHA-bound files, with untracked and ignored relevant inputs refused', 'testedBuildSourceCommit':build_commit,'buildInputAndTestDiff':'Historical consumer binary build differs from the candidate in source/test; it is historical evidence, not a candidate runtime build','manifests':codec_manifests},
 'librecad':{'consumerCommit':lc_commit,'consumerTree':lc_tree,'archive':str(lc),'archiveFiles':len(lc_files),'contentManifestSha256':lc_digest,'gitModeAndContentManifestSha256':lc_mode_digest,'ownerFiles':lc_owners,'archiveProvenance':'Historical receipt reports independent 6055-file archive equality to the listed commit/tree; current check rehashes all bytes/modes and checks seven prior owner blobs, not a fresh Git-tree comparison.','providerConfigurations':{'bundled':config['bundled'],'installed':config['system']},'installedHeaderManifestSha256':sha(header1),'installedHeaderFiles':17},
 'librecad3':{'localCachedOriginMasterCommit':lc3_commit,'tree':lc3_tree,'codecGitlink':gitlink,'gitlinkSrcTree':gitlink_src_tree,'codecCommittedParentSrcTree':source_tree,'candidateSourceFileSha256':sha(codec/'src/libdxfrw.cpp'),'ownerFiles':lc3_files,'sourceDeclaredDefaults':{'WITH_PERSISTENCE':'ON','WITH_DWG_IMPORT':'OFF'},'provider':'third_party/libdxfrw gitlink, added as CMake subdirectory and linked privately to persistence','historicalLocalControl':'docs/research/p8d-librecad3-current-codec-219b-2026-11-27.json','sourceSelection':'Read committed Git objects and cached ref only; the dirty LibreCAD_3 working tree is not treated as this commit or as a tested build.'},
 'freecad':{'baseCommit':free['sourceCommit'],'historicalSourceArchiveSha256':free['sourceArchiveSha256'],'trackedHistoricalPatchCount':67,'all67PatchHashesMatchHistoricalReceipt':True,'configuration':'macOS arm64 incremental headless FreeCADCmd with selected solid-strict Import.so and Draft Python modules, external installed dwg2dxf, individual shapes, isolated user configuration; see pinned workflow receipt.','workflowReceipt':'docs/research/p8d5-freecad-architectural-lineweight-rebind-2026-12-02.json','moduleSelection':'Workflow log identifies loadedImport; unusedHeadlessDefaultImport is a different file and was not the logged module.','sourceSelection':'The incremental FreeCAD source working tree has tracked modifications and is not represented as a clean base commit. Selected importer files and loaded binary are individually hashed; source archive and patch replay are historical evidence.'},
 'localArtifacts':hashes,'cmakeConfigurations':config,'verifier':'separately named current-snapshot adaptation of tools/research/inventory_four_provider_inputs_aa509.py','verifierSha256':sha(pathlib.Path(__file__)),
 'commands':['python3 tools/research/inventory_four_provider_inputs_aa509.py --codec-repo CODEC_REPO --integration-commit INTEGRATION_PARENT --librecad-archive LIBRECAD_ARCHIVE --librecad3-repo LIBRECAD3_REPO --output OUTPUT_JSON'],
 'disposition':'Input and provider identity pinned for these local snapshots including the exact uncommitted candidate; historical consumer binaries are not candidate builds. Source-family parity triage, other adapters, consumer rebuild/replay and original C0.1 exit remain open.',
 'limits':['Local cached LibreCAD_3 origin/master ref is a recorded Git snapshot, not a claim about current upstream state. Its default gitlink differs from the selected codec candidate; no LibreCAD_3 build against the candidate is claimed.','LibreCAD 4544 archive provenance and FreeCAD 67-patch replay are grounded in linked historical receipts; this run rechecks full current archive content and selected owners/loaded artifacts but does not reconstruct their historical original archive or relink FreeCAD.','The comparison combines selected local codec and LibreCAD build inputs, cached LibreCAD_3 committed configuration, and historical incremental FreeCAD artifacts; it is not four clean current-provider builds. The existing LibreCAD_3 two-revision inventory remains prior evidence, not a new qualification.','Before integration and for each future integration parent, verify or rebind this exact source/test snapshot to the actual committed archive and rerun against a clean relevant input checkout. Any differing tracked production/build/test input or untracked or ignored input requires exact-source revalidation or reopening before reuse; documentation-only differences do not.','No new provider runtime, native GUI, rendering, platform or broad DWG/DXF support qualification.']}
 output.write_text(json.dumps(receipt,indent=2)+'\n');print('PASS',output,'SHA256',sha(output));print('codec',codec_manifests);print('LibreCAD',len(lc_files),lc_digest,'LibreCAD_3',lc3_commit,gitlink,'FreeCAD',free['sourceCommit'])
