#!/usr/bin/env python3
"""Bind retained generator pair to already completed verifier result."""
from pathlib import Path
import argparse, hashlib, json
if not __debug__: raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--result',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args()
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
r=json.loads(a.result.read_text());selected={x['sample']:x['sourceSha256'] for x in r['pair']};assert set(selected)=={'source','destination'}
matches=[]
for p in Path('/private/tmp').glob('p6f-retained-p6f-owners-*/pair/*/receipt.json'):
 g=json.loads(p.read_text()); pairs={k:v['source']['sha256'] for k,v in g['samples'].items()}
 if pairs==selected:matches.append((p,g))
assert len(matches)==1,len(matches)
p,g=matches[0];folder=p.parent;files={}
for label,row in g['samples'].items():
 source=folder/(label+'-ac1012.dwg');assert sha(source)==selected[label];files[str(source)]={'sha256':sha(source),'kind':'generated source DWG'}
 for encoding in ('ascii','binary'):
  output=folder/(label+'-candidate-explicit-partial-'+encoding+'.dxf');expected=row['candidatePartial'][encoding]['outputSha256'];assert sha(output)==expected;files[str(output)]={'sha256':sha(output),'kind':'explicit-partial '+encoding+' DXF'}
  sent=folder/(label+'-candidate-strict-'+encoding+'.dxf');assert sent.read_bytes()==b'preserve prior DXF destination on refusal\n';files[str(sent)]={'sha256':sha(sent),'kind':'unchanged strict sentinel'}
result={'schema':'libdxfrw-p6f-retained-pair-binding-v1','verifierResult':str(a.result),'verifierResultSha256':sha(a.result),'generatorReceipt':str(p),'generatorReceiptSha256':sha(p),'retainedDirectory':str(folder),'sourceHashesMatchVerifierResult':True,'partialOutputHashesMatchGeneratorReceipt':True,'strictSentinelsMatchGeneratorContract':True,'files':files,'scope':'Generated controls only; not producer-authored organic loss or native clone evidence.'}
a.output.write_text(json.dumps(result,indent=2)+'\n');print('PASS',a.output,sha(a.output))
