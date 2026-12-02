# Run with ezdxf 1.4.5 from the keep selector output directory.
from pathlib import Path
import ezdxf
if not __debug__:raise SystemExit('Run without Python optimization')
for mode in (0,1,2,3):
    for encoding in ('ascii','binary'):
        for version,magic in [('r12','AC1009'),('r14','AC1014'),('r2000','AC1015'),('r2004','AC1018'),('r2007','AC1021')]:
            suffix = 'r2007.dxf' if version == 'r2007' else version + ('-corrected.dxf' if mode else '-default.dxf')
            path = Path(f'mode{mode}-{encoding}-{suffix}')
            assert magic.encode() in path.read_bytes()
            doc = ezdxf.readfile(path)
            items = list(doc.modelspace())
            assert len(items) == 1
            e = items[0]
            assert e.dxftype() == '3DFACE' and e.dxf.invisible_edges == 5
            assert [tuple(getattr(e.dxf,'vtx'+str(i))) for i in range(4)] == [(1.,2.,3.),(4.,5.,6.),(7.,8.,9.),(10.,11.,12.)]
            if version == 'r2007' and mode:
                assert e.dxf.shadow_mode == mode
            else:
                assert not e.dxf.hasattr('shadow_mode')
            print(path.name, 'PASS', magic, doc.dxfversion)
