#!/usr/bin/env python3
"""Bind six alpha revalidation receipts to their exact committed source.

Requires the retained scratch artifacts and local CAD input paths named by the receipts.
"""
import argparse, hashlib, json, pathlib, subprocess, tarfile, tempfile

if not __debug__:
    raise SystemExit('Run without Python optimization; checks require assertions')
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--repo', required=True, type=pathlib.Path)
parser.add_argument('--output', required=True, type=pathlib.Path)
args=parser.parse_args();repo=args.repo.resolve();target=args.output.resolve();out=target.parent
out.mkdir(parents=True,exist_ok=True)
commit='328278431e8d30389c872df19441831f4ba9cb65';sha=lambda p:hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
paths=subprocess.check_output(['git','-C',str(repo),'ls-tree','-r','--name-only',commit],text=True).splitlines();fixed={'CMakeLists.txt','libdxfrw_sources.cmake'}
groups={'270':[p for p in paths if p in fixed or p.startswith(('src/','dwg2dxf/','cmake/'))], '791':[p for p in paths if p in fixed or p.startswith(('src/','dwg2dxf/','tests/','cmake/'))]}
assert all(len(v)==int(k) for k,v in groups.items())
snapshots={'frozen-candidate':'/private/tmp/libdxfrw-three-alpha-implementation','consumer-and-freecad-codec-build':'/private/tmp/alpha-current-provider/source'}
names=['p0-c04-three-primitive-alpha-refusal-controls-2026-12-02.json','p0-nine-slice-alpha-rebind-2026-12-02.json','p0-prior-primitives-text-alpha-rebind-2026-12-02.json','p5d-two-slice-alpha-rebind-2026-12-02.json','p8-alpha-current-provider-2026-12-02.json','p8d5-freecad-architectural-alpha-rebind-2026-12-02.json']
with tempfile.TemporaryDirectory(prefix='alpha-328-archive-',dir=out) as temp:
    root=pathlib.Path(temp); proc=subprocess.Popen(['git','-C',str(repo),'archive',commit],stdout=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdout,mode='r|') as archive: archive.extractall(root,filter='data')
    assert proc.wait()==0
    manifests={}; comparisons={}
    for name,files in groups.items():
        retained=pathlib.Path('/private/tmp/three-alpha-'+name+'-manifest.txt'); actual=''.join(f'{p} {sha(root/p)}\n' for p in files)
        assert actual==retained.read_text()==pathlib.Path('/private/tmp/alpha-current-provider/'+name+'-manifest.txt').read_text()
        (out/('commit-'+name+'-manifest.txt')).write_text(actual)
        manifests[name]={'fileCount':len(files),'sha256':hashlib.sha256(actual.encode()).hexdigest(),'retainedManifest':str(retained)}
        for label,folder in snapshots.items():
            snap=pathlib.Path(folder);dirs=('src','dwg2dxf','cmake') if name=='270' else ('src','dwg2dxf','tests','cmake')
            seen={p.relative_to(snap).as_posix() for d in dirs for p in (snap/d).rglob('*') if p.is_file()}|fixed
            missing=sorted(set(files)-seen);extra=sorted(seen-set(files));different=[p for p in files if (snap/p).is_file() and sha(snap/p)!=sha(root/p)]
            allowed=['tests/__pycache__/run_dwg_helix_block_control.cpython-315.pyc'] if label=='frozen-candidate' and name=='791' else []
            assert not missing and set(extra).issubset(allowed) and not different,(label,name,missing,extra,different)
            comparisons.setdefault(label,{})[name]={'filesCompared':len(files),'missing':missing,'extra':extra,'different':different}
    docs=root/'docs/research';receipts={n:sha(docs/n) for n in names};data={n:json.loads((docs/n).read_text()) for n in names}
    focus,nine,prior,p5,p8,free=(data[n] for n in names)
    source_sha=sha(root/'src/libdxfrw.cpp');test_sha=sha(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')
    source_blob=subprocess.check_output(['git','hash-object',str(root/'src/libdxfrw.cpp')],text=True).strip()
    test_blob=subprocess.check_output(['git','hash-object',str(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')],text=True).strip()
    source_checks=tool_checks=artifact_checks=external_checks=0
    for entry in (focus,nine,prior,p5):
        assert entry['productionManifest']['sha256']==manifests['270']['sha256']
        assert entry['sourceTestManifest']['sha256']==manifests['791']['sha256']
        assert entry['sourceSha256']==source_sha and entry['testSha256']==test_sha
        for path,digest in entry['toolSha256'].items(): assert sha(root/path)==digest,path;tool_checks+=1
        for path,digest in entry['evidenceSha256'].items(): assert sha(path)==digest,path;artifact_checks+=1
        for path,digest in entry.get('externalInputSha256',{}).items(): assert sha(path)==digest,path;external_checks+=1
    for path,digest in nine['namedSourceAndTests'].items(): assert sha(root/path)==digest,path;source_checks+=1
    cp=p8['candidate'];cons=p8['consumer'];bulge=p8['closedBulge'];ell=p8['ellipse'];fs=free['sourceSnapshot'];wf=free['workflow'];ex=free['execution'];base=pathlib.Path('/private/tmp/alpha-current-provider')
    assert source_blob==cp['sourceBlob']==fs['sourceGitBlob'] and test_blob==cp['testBlob']==fs['testGitBlob']
    assert cp['patchSha256']==fs['patchSha256'] and fs['buildInputManifestSha256']==cp['manifest270Sha256']==manifests['270']['sha256']
    assert fs['sourceTestManifestSha256']==cp['manifest791Sha256']==manifests['791']['sha256']
    for name in names[4:]: assert sha(base/name)==receipts[name],name
    for path,digest in [(cp['patchPath'],cp['patchSha256']),(cp['manifest270Path'],cp['manifest270Sha256']),(cp['manifest791Path'],cp['manifest791Sha256']),(cp['libraryPath'],cp['librarySha256']),(base/'configure.log',cp['configureLogSha256']),(base/'build.log',cp['buildLogSha256']),(base/'install.log',cp['installLogSha256']),(cons['archiveVerificationPath'],cons['archiveVerificationSha256']),(cons['headerManifestPath'],cons['headerManifestSha256']),(cons['systemBinary'],cons['systemBinarySha256']),(cons['bundledBinary'],cons['bundledBinarySha256']),(bulge['bundledLogPath'],bulge['bundledLogSha256']),(bulge['systemLogPath'],bulge['systemLogSha256']),(bulge['peerReportPath'],bulge['peerReportSha256']),(ell['resultPath'],ell['resultSha256']),(base/'ellipse.log',ell['runLogSha256']),(ell['verifierPath'],ell['verifierSha256']),(ell['verifierDiffPath'],ell['verifierDiffSha256'])]: assert sha(path)==digest,path;artifact_checks+=1
    assert sha(root/'tools/research/verify_ellipse_alpha.py')==ell['verifierSha256']
    for row in bulge['peerReport']['files']:
        for item in (row,row['negative']): assert sha(item['path'])==item['sha256'];artifact_checks+=1
    for row in ell['result']['providers'].values():
        assert sha(row['binary'])==row['binarySha256'] and sha(row['log'])==row['logSha256'];artifact_checks+=2
    assert sha(base/'ellipse/source.dxf')==ell['result']['sourceSha256']
    for path,digest in [(fs['buildInputManifestPath'],fs['buildInputManifestSha256']),(fs['sourceTestManifestPath'],fs['sourceTestManifestSha256']),(wf['source'],wf['sourceSha256']),(wf['converter'],wf['converterSha256']),(wf['savedFCStd'],wf['savedSha256']),(base/'install/lib/libdxfrw.3.0.0.dylib',fs['installedLibrarySha256']),(base/'loader.log',fs['loaderLogSha256']),(base/'source.json',wf['libredwgJsonSha256']),(ex['commandFile'],ex['commandFileSha256']),(base/'workflow.FCMacro',ex['macroSha256']),(base/'bootstrap.FCMacro',ex['bootstrapSha256']),(base/'workflow.log',ex['logSha256']),(base/'workflow-result.json',ex['resultSha256']),(free['independentPeerReportPath'],free['independentPeerReportSha256'])]: assert sha(path)==digest,path;artifact_checks+=1
    for row in wf['handoffs']: assert sha(row['path'])==row['sha256'];artifact_checks+=1
    result={'schema':'libdxfrw-research-receipt-v1','date':'2026-12-02','status':'COMMITTED_ALPHA_SOURCE_BINDING_VERIFIED','commit':commit,'manifests':manifests,'snapshotComparisons':comparisons,'receiptSha256':{'docs/research/'+k:v for k,v in receipts.items()},'checks':{'namedSourceAndTestHashesMatched':source_checks,'declaredResearchToolHashesMatched':tool_checks,'retainedArtifactHashesMatched':artifact_checks,'externalInputHashesMatched':external_checks,'consumerAndFreecadReceiptsEqualRetainedCopies':True,'committedEllipseVerifierMatchesExecutedCopy':True,'freecadWorkflowEvidence':'MATCH'},'method':'Extract clean git archive at commit; enumerate tracked paths under src,dwg2dxf,tests,cmake plus two root build files; compare sorted path-space-SHA256-newline manifests against retained lists and both source snapshots; rehash receipt-named artifacts and tools.','verifier':'tools/research/verify_alpha_328_binding.py','verifierSha256':sha(pathlib.Path(__file__)),'commands':['python3 tools/research/verify_alpha_328_binding.py --repo REPO --output OUTPUT_JSON'],'limitations':['Both retained source snapshots match all 791 tracked files. The frozen candidate contains one additional untracked generated Python bytecode file, excluded from the manifest.','Binds existing bounded observations to a committed source tree; it does not rerun tests or broaden documented scopes.','Temporary artifacts and local CAD sample inputs are required for reproduction.']}
    target.write_text(json.dumps(result,indent=2)+'\n');print('PASS',target,'SHA256',sha(target));print('manifests',manifests['270']['sha256'],manifests['791']['sha256']);print('checks',source_checks,tool_checks,artifact_checks,external_checks)
