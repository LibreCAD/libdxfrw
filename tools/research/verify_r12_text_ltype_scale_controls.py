#!/usr/bin/env python3
"""Independent peer check for retained generated R12 TEXT scale controls."""
import hashlib
import json
import sys
from pathlib import Path
from inspect_r12_text_ltype_scale_baseline import observe
import ezdxf


def main():
    if len(sys.argv)!=2:
        raise SystemExit('expected retained output directory')
    root=Path(sys.argv[1]);files=sorted(p for p in root.glob('*.dxf')
        if p.name.endswith(('-r12-corrected.dxf','-r14.dxf','-r2000.dxf')))
    if len(files)!=72:
        raise ValueError('expected 72 retained corrected/modern outputs')
    results=[]
    for path in files:
        item=observe(path)
        if path.name.endswith('-r12-corrected.dxf'):
            version,scale,tags='AC1009',1.0,[]
        elif path.name.endswith('-r14.dxf'):
            version,scale,tags='AC1014',2.5,[2.5]
        else:
            version,scale,tags='AC1015',2.5,[2.5]
        binary=path.name.startswith('binary-')
        if (item['physicalHeaderVersion'],item['binary'],item['physicalGroup48'],item['peerScale']) != (version,binary,tags,scale):
            raise ValueError('unexpected physical version/scale: '+str(item))
        if item['peerInvisible']!=0 or item['peerText']!='HIDDEN' or item['peerInsertion']!=[1,2,0] or item['peerHeight']!=2.5:
            raise ValueError('unexpected peer TEXT state: '+str(item))
        results.append(item)
    print(json.dumps({'ezdxfVersion':ezdxf.__version__,'count':len(results),'outputs':results,
        'limits':['Generated ordinary TEXT only; AC1014 is upgraded to AC1015 in peer memory.',
                  'No native producer/rendering or other subtype fidelity qualification.']},indent=2))

if __name__=='__main__':
    main()
