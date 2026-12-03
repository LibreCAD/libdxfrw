#!/usr/bin/env python3
"""Check generated value and subtype baseline/candidate differentials."""
import argparse,hashlib,json,re
from pathlib import Path
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--baseline-values',required=True,type=Path);p.add_argument('--candidate-values',required=True,type=Path);p.add_argument('--baseline-values-log',required=True,type=Path);p.add_argument('--candidate-values-log',required=True,type=Path);p.add_argument('--baseline-subtypes',required=True,type=Path);p.add_argument('--candidate-subtypes',required=True,type=Path);p.add_argument('--baseline-subtypes-log',required=True,type=Path);p.add_argument('--candidate-subtypes-log',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args();sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
old=a.baseline_values_log.read_text().splitlines();new=a.candidate_values_log.read_text().splitlines();assert len(old)==len(new)==352
changed=[];unchanged=[]
for before,after in zip(old,new):
 x=before.split();y=after.split();assert x[0]==y[0];m=re.fullmatch(r'([aw])-(-?\d+)-(\d+)-([01])\.dxf',x[0]);assert m;typ,value,version=m[1],int(m[2]),int(m[3]);expected=(typ=='a' and value in (-1,0x02000080,0x03000080) and version in (10,12,13)) or (typ=='w' and 0<=value<=23 and version in (10,12))
 if expected:assert x[1:3]==['1','1'] and y[1:3]==['0','0'],(before,after);changed.append(x[0])
 else:
  assert before==after,(before,after)
  if x[1]=='1':assert (a.baseline_values/x[0]).read_bytes()==(a.candidate_values/y[0]).read_bytes(),x[0]
  unchanged.append(x[0])
assert len(changed)==114 and len(unchanged)==238
assert a.baseline_subtypes_log.read_bytes()==a.candidate_subtypes_log.read_bytes() and len(a.baseline_subtypes_log.read_text().splitlines())==204
files=sorted(a.baseline_subtypes.glob('*.dxf'));assert len(files)==204 and sorted(x.name for x in a.candidate_subtypes.glob('*.dxf'))==[x.name for x in files];assert all(f.read_bytes()==(a.candidate_subtypes/f.name).read_bytes() for f in files)
r={'status':'SELECTED_TEXT_APPEARANCE_DIFFERENTIAL','valueCases':352,'intendedRefusalChanges':len(changed),'unchangedStatusDiagnosticAndSuccessfulOutputCases':len(unchanged),'changedCases':changed,'subtypeCases':len(files),'subtypeOutputSha256':{f.name:sha(f) for f in files},'logSha256':{str(f):sha(f) for f in (a.baseline_values_log,a.candidate_values_log,a.baseline_subtypes_log,a.candidate_subtypes_log)},'limits':['Value differential checks refusal status and successful output identity; destination/state preservation and corrected retry are exercised separately by registered controls.','Subtype probes cover selected generated ATTRIB, ATTDEF, MTEXT, RTEXT, arc-aligned TEXT and further-derived base routes only.','No native rendering or broad subtype qualification.']};a.output.write_text(json.dumps(r,indent=2)+'\n');print('PASS 352 value cases, 114 intended refusals, 204 subtype cases',a.output)
