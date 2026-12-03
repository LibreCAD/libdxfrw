#!/usr/bin/env python3
"""Compare a selected nonzero TEXT shadowHandle path without asserting fidelity."""
import argparse,hashlib,json
from pathlib import Path
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--candidate',type=Path,required=True);p.add_argument('--baseline-log',type=Path,required=True);p.add_argument('--candidate-log',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
assert a.baseline_log.read_bytes()==a.candidate_log.read_bytes() and len(a.baseline_log.read_text().splitlines())==40
files=sorted(a.baseline.glob('*.dxf'));assert len(files)==40 and [f.name for f in files]==sorted(f.name for f in a.candidate.glob('*.dxf'));assert all(f.read_bytes()==(a.candidate/f.name).read_bytes() for f in files)
r={'status':'SELECTED_NONZERO_TEXT_SHADOW_HANDLE_DIFFERENTIAL','count':len(files),'baselineLogSha256':sha(a.baseline_log),'candidateLogSha256':sha(a.candidate_log),'outputSha256':{f.name:sha(f) for f in files},'limits':['A generated shadowHandle value 0x1234 and declared modes 0–3 only; status/diagnostic and output byte equality demonstrate the selected existing path is unchanged, not handle fidelity.','No producer, native rendering or general nonzero-handle qualification.']};a.output.write_text(json.dumps(r,indent=2)+'\n');print('PASS',len(files),a.output)
