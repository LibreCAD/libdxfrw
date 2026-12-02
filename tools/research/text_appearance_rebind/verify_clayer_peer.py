import json, sys
from pathlib import Path
import ezdxf
root=Path(sys.argv[1]); data=json.loads(Path(sys.argv[2]).read_text())
def one(kind, name, value):
 rows=[r for r in data['OBJECTS'] if r.get(kind)==name and (value is None or r.get('name')==value)]
 assert len(rows)==1
 return rows[0]
def tok(ref,role,value):return ref[0]==role and ref[-1]==value
control=one('object','BLOCK_CONTROL',None); model=one('object','BLOCK_HEADER','*Model_Space'); paper=one('object','BLOCK_HEADER','*Paper_Space'); line=one('entity','LINE',None)
assert tok(control['model_space'],3,23) and tok(control['paper_space'],3,24)
assert model['handle'][-1]==23 and tok(model['ownerhandle'],4,1) and model['is_xdic_missing']==0
assert tok(model['block_entity'],3,27) and len(model['entities'])==1 and tok(model['entities'][0],3,54) and tok(model['endblk_entity'],3,28)
assert tok(model['xref'],5,0) and tok(model['layout'],5,0) and paper['handle'][-1]==24
assert line['handle'][-1]==54 and tok(line['layer'],5,18) and line['start']==[1.,2.,0.] and line['end']==[4.,5.,0.]
print('LibreDWG source graph roles and geometry: PASS')
for name,count in [('layers-ascii.dxf',1),('layers-binary.dxf',1),('multi-ascii.dxf',17),('multi-binary.dxf',17)]:
 doc=ezdxf.readfile(root/name);audit=doc.audit();modelspace=doc.modelspace();lines=list(modelspace.query('LINE'))
 assert doc.dxfversion=='AC1024' and len(lines)==count and not audit.errors and not audit.fixes
 assert all(x.dxf.layer=='0' and x.dxf.owner==modelspace.block_record_handle for x in lines)
 if count==1:assert tuple(lines[0].dxf.start)==(1.,2.,0.) and tuple(lines[0].dxf.end)==(4.,5.,0.)
 print(name,'LINEs',len(lines),'model owner',modelspace.block_record_handle,'errors',len(audit.errors),'fixes',len(audit.fixes))
