#!/usr/bin/env python3
"""Independent selected-output check; requires ezdxf 1.4.5."""
import sys
import ezdxf

if ezdxf.__version__ != '1.4.5' or len(sys.argv) != 4:
    raise SystemExit('expected ezdxf 1.4.5 and exactly three DXF paths')
for name in sys.argv[1:]:
    doc = ezdxf.readfile(name)
    lines = list(doc.modelspace().query('LINE'))
    if (doc.dxfversion != 'AC1015' or len(lines) != 1
        or tuple(lines[0].dxf.start) != (1.25, -2.5, 0.0)
        or tuple(lines[0].dxf.end) != (3.75, 4.5, 0.0)):
        raise SystemExit('unexpected LINE or version: ' + name)
    audit = doc.audit()
    if audit.errors or audit.fixes:
        raise SystemExit('peer audit failed: ' + name)
    print('PASS:', name, 'AC1015 exact endpoints, no audit errors or fixes')
