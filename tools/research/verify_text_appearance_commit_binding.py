#!/usr/bin/env python3
"""Bind frozen TEXT color-name evidence to a clean current commit archive."""
import argparse,gzip,hashlib,json,subprocess,tarfile,tempfile
from pathlib import Path
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--repo',required=True,type=Path);p.add_argument('--commit',required=True);p.add_argument('--evidence-manifest',required=True,type=Path);p.add_argument('--additional-evidence-manifest',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args()
repo=a.repo.resolve();sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
def git(*args):return subprocess.check_output(['git','-C',str(repo),*args],text=True).strip()
commit=git('rev-parse',a.commit+'^{commit}');assert commit==git('rev-parse','HEAD^{commit}'),'commit must be the actual integration HEAD'
paths=['src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake'];assert not git('status','--porcelain=v1','--untracked-files=all','--',*paths),'tracked or untracked source/build/test changes';assert not git('ls-files','--others','--',*paths),'untracked or ignored relevant inputs'
expected_evidence='ac90d18871405902a5394c7619352c86ff7afdff9b6eda7cee39a9021d7f7beb';assert sha(a.evidence_manifest)==expected_evidence
entries=[]
for line in a.evidence_manifest.read_text().splitlines():
 h,path=line.split('  ',1);assert len(h)==64 and not Path(path).is_absolute() and '..' not in Path(path).parts;entries.append((path,h))
assert len(entries)==18 and len({p for p,_ in entries})==18
additional_sha='25f1442aee96b79e06a78b6c1f0b073f0cff09b8885f03548251732591c3fbc5';assert sha(a.additional_evidence_manifest)==additional_sha
additional=[]
for line in a.additional_evidence_manifest.read_text().splitlines():
 h,path=line.split('  ',1);assert len(h)==64 and not Path(path).is_absolute() and '..' not in Path(path).parts;additional.append((path,h))
assert len(additional)==25 and len({p for p,_ in additional})==25 and not set(p for p,_ in entries)&set(p for p,_ in additional)
tracked=git('ls-tree','-r','--name-only',commit).splitlines();fixed={'CMakeLists.txt','libdxfrw_sources.cmake'};groups={'270':[x for x in tracked if x in fixed or x.startswith(('src/','dwg2dxf/','cmake/'))],'791':[x for x in tracked if x in fixed or x.startswith(('src/','dwg2dxf/','tests/','cmake/'))]}
with tempfile.TemporaryDirectory(prefix='text-color-archive-') as temp:
 root=Path(temp);proc=subprocess.Popen(['git','-C',str(repo),'archive',commit],stdout=subprocess.PIPE)
 with tarfile.open(fileobj=proc.stdout,mode='r|') as tar:tar.extractall(root,filter='data')
 assert proc.wait()==0
 expected={'270':'8f3835718b60004000f72ca902f505866c8a29845ff28e7426b423a595cc1136','791':'80ee6a1c02020428e164d7e007ed3aeddf0d2949f19aaf0d3da0b1a86fe0709d'};manifests={}
 for key,files in groups.items():
  assert len(files)==int(key);manifest=''.join(f'{name} {sha(root/name)}\n' for name in files);digest=hashlib.sha256(manifest.encode()).hexdigest();assert digest==expected[key],key;manifests[key]={'count':len(files),'sha256':digest}
 for name,digest in entries+additional:assert sha(root/name)==digest,name
 cache=gzip.decompress((root/'tools/research/text_appearance_identity_revalidation/fixed-CMakeCache.txt.gz').read_bytes());cache_sha=hashlib.sha256(cache).hexdigest();assert cache_sha=='0d03f3bcae1c96069e2d9f08b289dd69b87be297b8b59203b72a17910aba971b'
 assert sha(root/'tools/research/text_appearance_identity_revalidation/270-manifest.txt')==expected['270'] and sha(root/'tools/research/text_appearance_identity_revalidation/791-manifest.txt')==expected['791']
 result={'schema':'libdxfrw-research-receipt-v1','status':'FROZEN_TEXT_APPEARANCE_EVIDENCE_BOUND_TO_CLEAN_CURRENT_COMMIT','commit':commit,'manifests':manifests,'evidenceManifestSha256':expected_evidence,'evidence':dict(entries),'additionalEvidenceManifestSha256':additional_sha,'additionalEvidence':dict(additional),'decompressedCmakeCacheSha256':cache_sha,'method':'git archive of actual clean integration HEAD; sorted tracked source/build/test path and file SHA-256 against frozen manifests; hash each of 43 specified research evidence files, verify decompressed identity cache and archived 270/791 manifests; reject untracked/ignored relevant inputs','verifierSha256':sha(Path(__file__)),'limits':['Source and evidence identity only; bounded controls and source/producer/native exclusions remain in the linked receipts.','Consumer and FIELD/TABLECONTENT evidence files are identity-bound here; their own receipts govern control and source limitations.']}
 a.output.write_text(json.dumps(result,indent=2)+'\n');print('PASS',a.output,sha(a.output))
