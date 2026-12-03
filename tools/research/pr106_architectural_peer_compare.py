#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare bounded model-space projections; does not prove full fidelity.

The explicit legacy constraint-layer mapping mirrors the current DXF writer;
it does not establish native equivalence of the two names.
Usage: script LIBREDWG_JSON ASCII_DXF BINARY_DXF
"""
import collections, json, math, sys, ezdxf
if len(sys.argv) != 4:
    raise SystemExit(__doc__)
j=json.load(open(sys.argv[1]));objs={o['handle'][-1]:o for o in j['OBJECTS'] if isinstance(o.get('handle'),list)}
layers={h:o['name'] for h,o in objs.items() if o.get('object')=='LAYER'}
def vec(x): return tuple(round(float(a),6) for a in x)
def scalar(x): return round(float(x),6)
def rad(x): return scalar(math.degrees(x)%360)
def ins_src(o):
    block=objs[o['block_header'][-1]];name=objs[block['block_entity'][-1]]['name']
    return (layers[o['layer'][-1]],name,vec(o['ins_pt']),vec(o['scale']),rad(o['rotation']),vec(o['extrusion']))
def ins_out(o):
    a=o.dxf
    return (a.layer,a.name,vec(a.insert),vec((a.xscale,a.yscale,a.zscale)),scalar(a.rotation%360),vec(a.get('extrusion',(0,0,1))))
def dim_src(o):
    return (('*ADSK_CONSTRAINTS' if layers[o['layer'][-1]] == '*LayerNameForDynamicConstraint' else layers[o['layer'][-1]]),objs[o['dimstyle'][-1]]['name'],vec(o['def_pt']),vec(o['xline1_pt']),vec(o['xline2_pt']),o['user_text'],rad(o['dim_rotation']),scalar(o['act_measurement']))
def dim_out(o):
    a=o.dxf
    return (a.layer,a.dimstyle,vec(a.defpoint),vec(a.defpoint2),vec(a.defpoint3),a.get('text',''),scalar(a.get('angle',0)%360),scalar(a.get('actual_measurement',0)))
def line_src(o): return (layers[o['layer'][-1]],vec(o['start']),vec(o['end']))
def line_out(o): return (o.dxf.layer,vec(o.dxf.start),vec(o.dxf.end))
for output in sys.argv[2:]:
    d=ezdxf.readfile(output);audit=d.audit();assert not audit.errors and not audit.fixes,(output,audit.errors,audit.fixes)
    for typ,srcKind,sfun,ofun in [('LINE','LINE',line_src,line_out),('INSERT','INSERT',ins_src,ins_out),('DIMENSION','DIMENSION_LINEAR',dim_src,dim_out)]:
        a=collections.Counter(sfun(o) for o in j['OBJECTS'] if o.get('entity')==srcKind and o.get('entmode')==2)
        b=collections.Counter(ofun(o) for o in d.modelspace().query(typ))
        if a!=b:
            print(output,typ,'mismatch','missing',a-b,'extra',b-a);raise SystemExit(1)
        print(output,typ,sum(a.values()),'matched')
    print(output,'audit zero errors/fixes')
