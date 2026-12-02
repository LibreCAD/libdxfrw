#!/usr/bin/env python3
"""Bind six lineweight receipts to the exact committed source and retained evidence."""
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
parser.add_argument('--repo',required=True,type=pathlib.Path)
parser.add_argument('--output',required=True,type=pathlib.Path)
args=parser.parse_args();repo=args.repo.resolve();target=args.output.resolve();out=target.parent
out.mkdir(parents=True,exist_ok=True)
commit='0d3430fb593c72b05a63773fffaad83b8cb552d8'
sha=lambda p:hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
paths=subprocess.check_output(['git','-C',str(repo),'ls-tree','-r','--name-only',commit],text=True).splitlines()
fixed={'CMakeLists.txt','libdxfrw_sources.cmake'}
groups={'270':[p for p in paths if p in fixed or p.startswith(('src/','dwg2dxf/','cmake/'))],
        '791':[p for p in paths if p in fixed or p.startswith(('src/','dwg2dxf/','tests/','cmake/'))]}
assert all(len(v)==int(k) for k,v in groups.items())
snapshots={'frozen-candidate':'/private/tmp/libdxfrw-lineweight-implementation',
           'consumer-and-freecad-codec-build':'/private/tmp/lineweight-current-provider/source'}
names=['p0-c04-legacy-primitive-lineweight-refusal-controls-2026-12-02.json',
       'p0-nine-slice-lineweight-rebind-2026-12-02.json',
       'p0-prior-writer-lineweight-rebind-2026-12-02.json',
       'p5d-two-slice-lineweight-rebind-2026-12-02.json',
       'p8-lineweight-current-provider-2026-12-02.json',
       'p8d5-freecad-architectural-lineweight-rebind-2026-12-02.json']
with tempfile.TemporaryDirectory(prefix='lineweight-0d-archive-',dir=out) as temp:
 root=pathlib.Path(temp);proc=subprocess.Popen(['git','-C',str(repo),'archive',commit],stdout=subprocess.PIPE)
 with tarfile.open(fileobj=proc.stdout,mode='r|') as archive:archive.extractall(root,filter='data')
 assert proc.wait()==0
 manifests={};comparisons={}
 for name,files in groups.items():
  retained=pathlib.Path('/private/tmp/lineweight-'+name+'-manifest.txt');consumer=pathlib.Path('/private/tmp/lineweight-current-provider/'+name+'-manifest.txt')
  actual=''.join(f'{p} {sha(root/p)}\n' for p in files)
  assert actual==retained.read_text()==consumer.read_text()
  (out/('lineweight-0d-commit-'+name+'-manifest.txt')).write_text(actual)
  manifests[name]={'fileCount':len(files),'sha256':hashlib.sha256(actual.encode()).hexdigest(),'retainedManifest':str(retained),'consumerManifest':str(consumer)}
  for label,folder in snapshots.items():
   snap=pathlib.Path(folder);dirs=('src','dwg2dxf','cmake') if name=='270' else ('src','dwg2dxf','tests','cmake')
   seen={p.relative_to(snap).as_posix() for d in dirs for p in (snap/d).rglob('*') if p.is_file()}|fixed
   missing=sorted(set(files)-seen);extra=sorted(seen-set(files));different=[p for p in files if (snap/p).is_file() and sha(snap/p)!=sha(root/p)]
   allowed=[p for p in extra if '__pycache__/' in p and p.endswith('.pyc')]
   assert not missing and set(extra)==set(allowed) and not different,(label,name,missing,extra,different)
   comparisons.setdefault(label,{})[name]={'filesCompared':len(files),'missing':missing,'extra':extra,'different':different}
 docs=root/'docs/research';receipts={n:sha(docs/n) for n in names};data={n:json.loads((docs/n).read_text()) for n in names}
 focus,nine,prior,p5,consumer,free=(data[n] for n in names)
 source_sha=sha(root/'src/libdxfrw.cpp');test_sha=sha(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')
 source_blob=subprocess.check_output(['git','hash-object',str(root/'src/libdxfrw.cpp')],text=True).strip();test_blob=subprocess.check_output(['git','hash-object',str(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')],text=True).strip()
 checks={'declaredResearchToolHashesMatched':0,'retainedArtifactHashesMatched':0,'externalInputHashesMatched':0,'namedSourceAndTestHashesMatched':0,'consumerAndFreecadPathHashPairsMatched':0}
 for entry in (focus,nine,prior,p5):
  assert entry['productionManifest']['sha256']==manifests['270']['sha256'] and entry['sourceTestManifest']['sha256']==manifests['791']['sha256']
  assert entry['sourceSha256']==source_sha and entry['testSha256']==test_sha
  for path,digest in entry['toolSha256'].items():assert sha(root/path)==digest,path;checks['declaredResearchToolHashesMatched']+=1
  for path,digest in entry['evidenceSha256'].items():assert sha(path)==digest,path;checks['retainedArtifactHashesMatched']+=1
  for path,digest in entry.get('externalInputSha256',{}).items():assert sha(path)==digest,path;checks['externalInputHashesMatched']+=1
 for path,digest in nine['namedSourceAndTests'].items():assert sha(root/path)==digest,path;checks['namedSourceAndTestHashesMatched']+=1
 def check_path_pairs(value):
  if isinstance(value,dict):
   if isinstance(value.get('path'),str) and isinstance(value.get('sha256'),str):
    assert sha(value['path'])==value['sha256'],value['path'];checks['consumerAndFreecadPathHashPairsMatched']+=1
   for v in value.values():check_path_pairs(v)
  elif isinstance(value,list):
   for v in value:check_path_pairs(v)
 for entry in (consumer,free):check_path_pairs(entry)
 cp=consumer['source'];fs=free['sourceSnapshot']
 for s in (cp,fs):
  assert s['productionManifest']['sha256']==manifests['270']['sha256'] and s['sourceTestManifest']['sha256']==manifests['791']['sha256']
  assert s['sourceGitBlob']==source_blob and s['testGitBlob']==test_blob
 ellipse=consumer['ellipse'];assert sha(root/'tools/research/verify_ellipse_lineweight.py')==ellipse['peerVerifier']['sha256']
 bulge=json.loads(pathlib.Path(consumer['closedBulge']['peerReport']['path']).read_text())
 for row in bulge['files']:
  for item in (row,row['negative']):assert sha(item['path'])==item['sha256'];checks['retainedArtifactHashesMatched']+=1
  assert row['peerAuditErrors']==0 and row['peerAuditFixes']==0 and row['negative']['freshOriginalRetry']=='PASS'
 er=json.loads(pathlib.Path(ellipse['result']['path']).read_text());consumer_root=pathlib.Path('/private/tmp/librecad-pr106-provider.8fVF3w/lc-src')
 for path,digest in er['consumerOwnerHashes'].items():assert sha(consumer_root/path)==digest,path;checks['namedSourceAndTestHashesMatched']+=1
 assert er['codecBuildInputManifestSha256']==manifests['270']['sha256']
 assert er['providers']['bundled']['assertions']==er['providers']['installed']['assertions']==110
 for row in er['providers'].values():assert sha(row['binary'])==row['binarySha256'] and sha(row['log'])==row['logSha256'];checks['retainedArtifactHashesMatched']+=2
 wf=free['workflow'];assert sha(wf['source'])==wf['sourceSha256'] and sha(wf['converter'])==wf['converterSha256'] and sha(wf['savedFCStd'])==wf['savedSha256']
 assert [row['returncode'] for row in wf['processes']]==[1,0] and wf['remainingLinesVerified']==21 and wf['expectedModelspaceLines']==22 and wf['scaling']==25.4
 assert free['wrapperExitCode']==0 and free['successMarker'] in pathlib.Path(free['log']['path']).read_text()
 peer=json.loads(pathlib.Path(free['peer']['report']['path']).read_text());assert peer['status']=='PASS' and peer['modelspaceLinesMatched']==22
 for row in wf['handoffs']:assert sha(row['path'])==row['sha256'];checks['retainedArtifactHashesMatched']+=1
 result={'schema':'libdxfrw-research-receipt-v1','date':'2026-12-02','status':'COMMITTED_LINEWEIGHT_SOURCE_BINDING_VERIFIED','commit':commit,'manifests':manifests,'snapshotComparisons':comparisons,'receiptSha256':{'docs/research/'+k:v for k,v in receipts.items()},'sourceGitBlob':source_blob,'testGitBlob':test_blob,'checks':checks,'committedEllipseVerifierMatchesExecutedCopy':True,'method':'Extract a clean git archive at commit; enumerate tracked paths under src,dwg2dxf,tests,cmake plus two root build files; compare sorted path-space-SHA256-newline lists to retained manifests and independently retained source snapshots; rehash receipt-named sources, tools, outputs, logs and external inputs.','verifier':'tools/research/verify_lineweight_0d_binding.py','verifierSha256':sha(pathlib.Path(__file__)),'commands':['python3 tools/research/verify_lineweight_0d_binding.py --repo REPO --output OUTPUT_JSON'],'limitations':['Comparison excludes only additional generated Python bytecode, if present, and records any such files.','Binds existing bounded observations to the committed source; does not rerun tests or broaden documented support scopes.','Temporary artifacts and local CAD sample inputs are required to reproduce the full binding.']}
 target.write_text(json.dumps(result,indent=2)+'\n');print('PASS',target,'SHA256',sha(target));print('manifests',manifests['270']['sha256'],manifests['791']['sha256']);print('checks',checks)
