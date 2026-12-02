#!/usr/bin/env python3
"""Create generated DXFs for AC1024 layer capture-budget controls.

Requires ezdxf 1.4.5. Convert each directory to DWG with ODAFileConverter
27.1 targeting ACAD2010 before running the C++ controls. DWG hashes are
producer-run specific; record the actual inputs used by each run.
"""
import pathlib
import sys
import ezdxf

root = pathlib.Path(sys.argv[1])
budget = root / 'budget-in'
large = root / 'large-in'
budget.mkdir(parents=True, exist_ok=True)
large.mkdir(parents=True, exist_ok=True)
for count in (6, 7, 256, 257):
    doc = ezdxf.new('R2010')
    for i in range(count - 2):
        doc.layers.new(f'BOUND_{i}')
    doc.modelspace().add_line((0, 0), (1, 0))
    doc.saveas(budget / f'layer-{count}.dxf')
doc = ezdxf.new('R2010')
doc.appids.new('LARGE_TEST')
doc.layers.get('0').set_xdata('LARGE_TEST', [(1000, 'x' * 200)] * 8)
doc.modelspace().add_line((0, 0), (1, 0))
doc.saveas(large / 'oversized.dxf')
