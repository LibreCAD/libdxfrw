#!/usr/bin/env python3
"""Bind the separately retained generated P6-F pair to its producer receipt."""
import argparse, hashlib, json
from pathlib import Path
if not __debug__:
    raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--rebind',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args()
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
r=json.loads(a.rebind.read_text());root=Path(r['retainedArtifacts']);receipts=list((root/'pair').glob('*/receipt.json'));assert len(receipts)==1
rp=receipts[0];pair=json.loads(rp.read_text());base=rp.parent
expected={row['sample']:row['sourceSha256'] for row in r['pair']}
verified={}
for label in ('source','destination'):
 row=pair['samples'][label];source=base/(label+'-ac1012.dwg');assert sha(source)==row['source']['sha256']==expected[label]
 verified[label]={'source':{'path':str(source),'sha256':sha(source)},'strict':{},'partial':{}}
 for encoding,key in (('ascii','candidateStrict'),('binary','candidateStrictBinary')):
  result=row[key];target=base/(label+'-candidate-strict-'+encoding+'.dxf');assert result['exitCode']==1 and result['destinationPreservedOnRefusal'] and target.read_bytes()==b'preserve prior DXF destination on refusal\n'
  verified[label]['strict'][encoding]={'path':str(target),'sha256':sha(target),'sentinelPreserved':True}
 for encoding in ('ascii','binary'):
  result=row['candidatePartial'][encoding];target=base/(label+'-candidate-explicit-partial-'+encoding+'.dxf');assert result['exitCode']==0 and sha(target)==result['outputSha256'];assert result['independentDxfAudit'] is not None
  verified[label]['partial'][encoding]={'path':str(target),'sha256':sha(target),'generatorAuditFieldNonNull':True}
files=sorted(p for p in base.rglob('*') if p.is_file());manifest=''.join(f'{p.relative_to(base).as_posix()} {sha(p)}\n' for p in files)
out={'schema':'libdxfrw-research-receipt-v1','status':'RETAINED_GENERATED_PAIR_BOUND_TO_CURRENT_SNAPSHOT_REVALIDATION','verifierSha256':sha(Path(__file__)),'rebindReceipt':str(a.rebind),'rebindReceiptSha256':sha(a.rebind),'pairReceipt':str(rp),'pairReceiptSha256':sha(rp),'pairDirectory':str(base),'fileCount':len(files),'fileManifestSha256':hashlib.sha256(manifest.encode()).hexdigest(),'files':{p.relative_to(base).as_posix():sha(p) for p in files},'selected':verified,'limits':['The pair is generated, not native clone or organic producer evidence.','This binder compares partial output hashes to the generator receipt and checks its audit field is non-null; it does not independently replay an output reader. The 172-case partial selector reopens admitted output with the same codec; AC1027 partial refusal and parent native gates remain open.','Pair files remain local scratch artifacts; no DWG/DXF fixture is added to the repository.']}
a.output.write_text(json.dumps(out,indent=2)+'\n');print('PASS',a.output,sha(a.output))
