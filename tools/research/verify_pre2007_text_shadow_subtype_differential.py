#!/usr/bin/env python3
"""Compare selected specialized TEXT subtype outputs around the shadow guard."""
import argparse,hashlib,json
from pathlib import Path
if not __debug__:raise SystemExit('Run without Python optimization')
p=argparse.ArgumentParser();p.add_argument('--baseline',required=True,type=Path);p.add_argument('--candidate',required=True,type=Path);p.add_argument('--baseline-log',required=True,type=Path);p.add_argument('--candidate-log',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args();sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
assert a.baseline_log.read_bytes()==a.candidate_log.read_bytes() and len(a.baseline_log.read_text().splitlines())==340
files=sorted(a.baseline.glob('*.dxf'));assert len(files)==340 and [f.name for f in files]==sorted(f.name for f in a.candidate.glob('*.dxf'));assert all(f.read_bytes()==(a.candidate/f.name).read_bytes() for f in files)
r={'status':'SELECTED_TEXT_SHADOW_SUBTYPE_DIFFERENTIAL','count':len(files),'baselineLogSha256':sha(a.baseline_log),'candidateLogSha256':sha(a.candidate_log),'outputSha256':{f.name:sha(f) for f in files},'limits':['Selected generated ATTRIB, ATTDEF, MTEXT, RTEXT, arc-aligned TEXT and further-derived base routes only; direct ordinary-derived route is tested separately.','No general subtype, native rendering or shadowHandle qualification.']};a.output.write_text(json.dumps(r,indent=2)+'\n');print('PASS',len(files),a.output)
