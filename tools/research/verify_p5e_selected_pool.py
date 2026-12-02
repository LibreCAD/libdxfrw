#!/usr/bin/env python3
"""Selected peer and forwarding-callback correlation; no wire/native proof."""
import argparse,copy,hashlib,json
from pathlib import Path
if not __debug__:raise SystemExit('Run without optimization')
parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path,required=True);parser.add_argument('--peer',type=Path,required=True);parser.add_argument('--capture',type=Path,required=True);parser.add_argument('--strict-dxf',type=Path,required=True);parser.add_argument('--strict-exit',type=Path,required=True);parser.add_argument('--strict-log',type=Path,required=True);args=parser.parse_args();src=args.source;peer=json.loads(args.peer.read_text());lines=args.capture.read_text().splitlines()
assert hashlib.sha256(src.read_bytes()).hexdigest()=='9c40870a93a299f9d0ddbc1b35da363e1cf2dbed112d7413423643182eb97142' and src.read_bytes()[:6]==b'AC1021'
expected=['DICT 33dd c Standard=33de','DICT 77bbf 33de ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP=77bc0','TABLESTYLE 33de 33dd 77bbf Standard rows=3','CELLSTYLEMAP 77bc0 77bbf cells=3','CELL 1 _TITLE 512 5 6 f','CELL 2 _HEADER 512 5 4.5 f','CELL 3 _DATA 512 2 4.5 f','READ 1']
def check(data,observed):
 objects=data['OBJECTS'];handled=[o for o in objects if isinstance(o.get('handle'),list) and o['handle']];idx={o['handle'][-1]:o for o in handled};assert len(idx)==len(handled)
 nod,table_dict,style,ext,cell,txt=[idx[h] for h in (0xc,0x33dd,0x33de,0x77bbf,0x77bc0,0xf)]
 assert [o['object'] for o in (nod,table_dict,style,ext,cell,txt)]==['DICTIONARY','DICTIONARY','TABLESTYLE','DICTIONARY','CELLSTYLEMAP','STYLE']
 assert nod['items']['ACAD_TABLESTYLE'][-1]==0x33dd and table_dict['ownerhandle'][-1]==0xc and table_dict['items']=={'Standard':[2,2,0x33de,0x33de]}
 assert style['ownerhandle'][-1]==0x33dd and style['name']=='Standard' and style['xdicobjhandle'][-1]==0x77bbf
 assert ext['ownerhandle'][-1]==0x33de and list(ext['items'])==['ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP'] and ext['items']['ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP'][-1]==0x77bc0 and cell['ownerhandle'][-1]==0x77bbf
 assert txt['name']=='STANDARD' and txt['ownerhandle'][-1]==3
 cells=cell['cells'];assert len(cells)==3
 assert [(c['id'],c['name'],c['cellstyle.content_format.value_data_type'],c['cellstyle.content_format.cell_alignment'],c['cellstyle.content_format.text_height'],c['cellstyle.content_format.text_style'][-1]) for c in cells]==[(1,'_TITLE',512,5,6.0,15),(2,'_HEADER',512,5,4.5,15),(3,'_DATA',512,2,4.5,15)]
 assert all(observed.count(line)==1 for line in expected)
check(peer,lines)
for label,edit in [('map owner',lambda ix:ix[0x77bc0]['ownerhandle'].__setitem__(-1,0x33de)),('extension target',lambda ix:ix[0x77bbf]['items']['ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP'].__setitem__(-1,0x33de)),('style order',lambda ix:ix[0x77bc0]['cells'].reverse()),('content value',lambda ix:ix[0x77bc0]['cells'][0].__setitem__('cellstyle.content_format.text_height',7.0))]:
 mut=copy.deepcopy(peer);ix={o['handle'][-1]:o for o in mut['OBJECTS'] if isinstance(o.get('handle'),list) and o['handle']};edit(ix)
 try:check(mut,lines)
 except AssertionError:pass
 else:raise AssertionError(label+' accepted')
 print(label,'detached peer mutation rejected')
for label,edit in [('duplicate identity',lambda o:o['OBJECTS'].append(copy.deepcopy(next(x for x in o['OBJECTS'] if x.get('handle',[])[-1:]==[0x77bc0]))))]:
 mut=copy.deepcopy(peer);edit(mut)
 try:check(mut,lines)
 except AssertionError:pass
 else:raise AssertionError(label+' accepted')
 print(label,'detached peer mutation rejected')
mut=list(lines);mut[mut.index(expected[6])]=expected[5]
try:check(peer,mut)
except AssertionError:pass
else:raise AssertionError('callback mutation accepted')
print('callback duplicate/missing detached mutation rejected')
check(peer,lines)
assert args.strict_exit.read_text().strip()=='1' and args.strict_dxf.read_bytes()==b'P5E_DESTINATION_SENTINEL\n' and 'strict-complete conversion requires successful, complete DWG read disposition' in args.strict_log.read_text()
print('PASS unchanged retry and strict refusal preserves destination')
