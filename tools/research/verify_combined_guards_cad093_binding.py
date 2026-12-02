#!/usr/bin/env python3
"""Bind six retained combined-guard receipts to their exact committed inputs.

Requires the local scratch artifacts and CAD sample paths named by the receipts.
"""
import argparse, hashlib, json, pathlib, subprocess, tarfile, tempfile

if not __debug__:
    raise SystemExit('Run without Python optimization; checks require assertions')
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--repo', required=True, type=pathlib.Path)
parser.add_argument('--output', required=True, type=pathlib.Path)
args = parser.parse_args()
repo = args.repo.resolve(); target = args.output.resolve(); out = target.parent
out.mkdir(parents=True, exist_ok=True)
commit = 'cad0936fe778ee3bd375028238f4c7b405fc5083'
sha = lambda p: hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
paths = subprocess.check_output(['git','-C',str(repo),'ls-tree','-r','--name-only',commit], text=True).splitlines()
fixed = {'CMakeLists.txt','libdxfrw_sources.cmake'}
groups = {'270':[p for p in paths if p in fixed or p.startswith(('src/','dwg2dxf/','cmake/'))],
          '791':[p for p in paths if p in fixed or p.startswith(('src/','dwg2dxf/','tests/','cmake/'))]}
assert all(len(v)==int(k) for k,v in groups.items())
snapshots = {'frozen-candidate':'/private/tmp/libdxfrw-r12-text-primitive-combined',
             'test-revalidation':'/private/tmp/libdxfrw-combined-revalidation',
             'consumer-codec-build':'/private/tmp/p8-combined-guards-a899/source',
             'freecad-codec-build':'/private/tmp/freecad-combined-text-primitive/src'}
names = ['p0-c04-r12-text-linetype-scale-refusal-2026-12-02.json',
         'p0-nine-slice-combined-rebind-2026-12-02.json',
         'p0-primitive-line-combined-rebind-2026-12-02.json',
         'p5d-two-slice-combined-rebind-2026-12-02.json',
         'p8-combined-guards-current-provider-2026-12-02.json',
         'p8d5-freecad-architectural-combined-text-primitive-rebind-2026-12-02.json']
with tempfile.TemporaryDirectory(prefix='cad093-archive-', dir=out) as temp:
    root = pathlib.Path(temp)
    proc = subprocess.Popen(['git','-C',str(repo),'archive',commit], stdout=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdout, mode='r|') as archive:
        archive.extractall(root, filter='data')
    assert proc.wait()==0
    manifests={}; comparisons={}
    for name, files in groups.items():
        retained=pathlib.Path('/private/tmp/combined-'+name+'-manifest.txt')
        expected=retained.read_text(); actual=''.join(f'{p} {sha(root/p)}\n' for p in files)
        assert actual==expected
        assert actual==pathlib.Path('/private/tmp/p8-combined-guards-a899/'+name+'-manifest.txt').read_text()
        (out/('commit-'+name+'-manifest.txt')).write_text(actual)
        manifests[name]={'fileCount':len(files),'sha256':hashlib.sha256(actual.encode()).hexdigest(), 'retainedManifest':str(retained)}
        for label, folder in snapshots.items():
            snap=pathlib.Path(folder); dirs=('src','dwg2dxf','cmake') if name=='270' else ('src','dwg2dxf','tests','cmake')
            seen={p.relative_to(snap).as_posix() for d in dirs for p in (snap/d).rglob('*') if p.is_file()}|fixed
            missing=sorted(set(files)-seen); extra=sorted(seen-set(files)); different=[p for p in files if (snap/p).is_file() and sha(snap/p)!=sha(root/p)]
            expected_extra = ['tests/__pycache__/run_dwg_helix_block_control.cpython-315.pyc'] if label=='test-revalidation' and name=='791' else []
            assert not missing and set(extra).issubset(expected_extra) and not different, (label,name,missing,extra,different)
            comparisons.setdefault(label,{})[name]={'filesCompared':len(files),'missing':missing,'extra':extra,'different':different}
    docs=root/'docs/research'; receipts={n:sha(docs/n) for n in names}; data={n:json.loads((docs/n).read_text()) for n in names}
    text,nine,primitive,p5,p8,free=(data[n] for n in names)
    assert sha(root/'src/libdxfrw.cpp')==text['source']['sourceSha256']
    assert sha(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')==text['source']['testSha256']
    assert text['source']['trackedSourceTestManifestSha256']==manifests['791']['sha256']
    assert text['source']['buildInputManifestSha256']==manifests['270']['sha256']
    source_checks=0; tool_checks=0; artifact_checks=0; external_checks=0
    for entry in (nine,primitive,p5):
        assert entry['productionManifest']['sha256']==manifests['270']['sha256']
        assert entry['sourceTestManifest']['sha256']==manifests['791']['sha256']
        assert entry['sourceSha256']==text['source']['sourceSha256'] and entry['testSha256']==text['source']['testSha256']
        for path,digest in entry['toolSha256'].items():
            assert sha(root/path)==digest, path; tool_checks+=1
        for path,digest in entry.get('evidenceSha256',{}).items():
            assert sha(path)==digest, path; artifact_checks+=1
        for path,digest in entry.get('externalInputSha256',{}).items():
            assert sha(path)==digest, path; external_checks+=1
    for path,digest in nine['namedSourceAndTests'].items():
        assert sha(root/path)==digest, path; source_checks+=1
    for path,digest in text['researchInputs'].items():
        assert sha(root/path)==digest, path; tool_checks+=1
    tv=text['validation']
    for path,key in [('/private/tmp/r12-text-primitive-ctest.log','ctestLogSha256'),('/private/tmp/libdxfrw-r12-text-primitive-build/tests/libdxfrw_dwg_entity_table_ref_diagnostic_tests','testBinarySha256'),('/private/tmp/r12-text-scale-combined.log','retainedLogSha256'),('/private/tmp/r12-text-scale-combined-peer.json','peerReportSha256'),('/private/tmp/r12-text-scale-subtype-old.log','subtypeLogSha256'),('/private/tmp/r12-text-scale-subtype-new.log','subtypeLogSha256'),('/private/tmp/r12-text-scale-subtype-baseline','subtypeBaselineBinarySha256'),('/private/tmp/r12-text-scale-subtype-candidate','subtypeCandidateBinarySha256')]:
        assert sha(path)==tv[key],path;artifact_checks+=1
    assert sha('/private/tmp/p8-combined-guards-a899/p8-combined-guards-current-provider-2026-12-02.json')==receipts[names[4]]
    cp=p8['candidate']; cons=p8['consumer']; bulge=p8['closedBulge']; ell=p8['ellipse']; base=pathlib.Path('/private/tmp/p8-combined-guards-a899')
    source_blob=subprocess.check_output(['git','hash-object',str(root/'src/libdxfrw.cpp')],text=True).strip()
    test_blob=subprocess.check_output(['git','hash-object',str(root/'tests/dwg_entity_table_ref_diagnostic_tests.cpp')],text=True).strip()
    assert source_blob==cp['sourceBlob']==text['source']['sourceGitBlob']==free['sourceSnapshot']['sourceGitBlob']
    assert test_blob==cp['testBlob']==text['source']['testGitBlob']==free['sourceSnapshot']['testGitBlob']
    assert cp['patchSha256']==text['source']['combinedPatchSha256']==free['sourceSnapshot']['patchSha256']
    assert cp['manifest270Sha256']==manifests['270']['sha256'] and cp['manifest791Sha256']==manifests['791']['sha256']
    for path,digest in [(cp['patchPath'],cp['patchSha256']),(cp['manifest270Path'],cp['manifest270Sha256']),(cp['manifest791Path'],cp['manifest791Sha256']),(cp['libraryPath'],cp['librarySha256']),(base/'configure.log',cp['configureLogSha256']),(base/'build.log',cp['buildLogSha256']),(base/'install.log',cp['installLogSha256']),(cons['archiveVerificationPath'],cons['archiveVerificationSha256']),(cons['headerManifestPath'],cons['headerManifestSha256']),(cons['systemBinary'],cons['systemBinarySha256']),(cons['bundledBinary'],cons['bundledBinarySha256']),(bulge['bundledLogPath'],bulge['bundledLogSha256']),(bulge['systemLogPath'],bulge['systemLogSha256']),(bulge['peerReportPath'],bulge['peerReportSha256']),(ell['resultPath'],ell['resultSha256']),(base/'ellipse.log',ell['runLogSha256']),(ell['verifierPath'],ell['verifierSha256']),(ell['verifierDiffPath'],ell['verifierDiffSha256'])]:
        assert sha(path)==digest,path;artifact_checks+=1
    assert sha(root/'tools/research/verify_ellipse_combined.py')==ell['verifierSha256']
    for row in bulge['peerReport']['files']:
        for record in (row,row['negative']):assert sha(record['path'])==record['sha256'];artifact_checks+=1
    for row in ell['result']['providers'].values():
        assert sha(row['binary'])==row['binarySha256'] and sha(row['log'])==row['logSha256'];artifact_checks+=2
    assert sha(base/'ellipse/source.dxf')==ell['result']['sourceSha256']
    fs=free['sourceSnapshot']; wf=free['workflow']; ex=free['execution']; fb=pathlib.Path('/private/tmp/freecad-combined-text-primitive')
    assert fs['buildInputManifestSha256']==manifests['270']['sha256']
    for path,digest in [(fs['manifestPath'],fs['buildInputManifestSha256']),(wf['source'],wf['sourceSha256']),(wf['converter'],wf['converterSha256']),(wf['savedFCStd'],wf['savedSha256']),(fb/'install/lib/libdxfrw.3.0.0.dylib',fs['installedLibrarySha256']),(fb/'loader.log',fs['loaderLogSha256']),(fb/'source.json',wf['libredwgJsonSha256']),(ex['commandFile'],ex['commandFileSha256']),(fb/'workflow.FCMacro',ex['macroSha256']),(fb/'bootstrap.FCMacro',ex['bootstrapSha256']),(fb/'workflow.log',ex['logSha256']),(fb/'workflow-result.json',ex['resultSha256'])]:
        assert sha(path)==digest,path;artifact_checks+=1
    for row in wf['handoffs']:
        assert sha(row['path'])==row['sha256'];artifact_checks+=1
    result={'schema':'libdxfrw-research-receipt-v1','date':'2026-12-02','status':'COMMITTED_COMBINED_SOURCE_BINDING_VERIFIED','commit':commit,'manifests':manifests,'snapshotComparisons':comparisons,'receiptSha256':{'docs/research/'+k:v for k,v in receipts.items()},'checks':{'namedSourceAndTestHashesMatched':source_checks,'declaredResearchToolHashesMatched':tool_checks,'retainedArtifactHashesMatched':artifact_checks,'externalInputHashesMatched':external_checks,'consumerReceiptEqualsRetainedCopy':True,'committedEllipseVerifierMatchesExecutedCopy':True,'freecadWorkflowEvidence':'MATCH'},'method':'Extract clean git archive at commit; enumerate tracked paths under src, dwg2dxf, tests and cmake plus two root build files; compare sorted path-space-SHA256-newline manifests against retained lists and four complete snapshots; rehash receipt-named artifacts and tools.','verifier':'tools/research/verify_combined_guards_cad093_binding.py','verifierSha256':sha(pathlib.Path(__file__)),'commands':['python3 tools/research/verify_combined_guards_cad093_binding.py --repo REPO --output OUTPUT_JSON'],'limitations':['All four retained source/test snapshots match all 791 tracked files. The test-revalidation snapshot has one additional untracked generated Python bytecode file; no tracked test-file differences were found.','Binds existing bounded observations to a committed source tree; it does not rerun tests or broaden their documented scopes.','Temporary artifacts and local CAD sample inputs are required for reproduction.']}
    target.write_text(json.dumps(result,indent=2)+'\n')
    print('PASS',target,'SHA256',sha(target));print('manifests',manifests['270']['sha256'],manifests['791']['sha256']);print('checks',source_checks,tool_checks,artifact_checks,external_checks)
