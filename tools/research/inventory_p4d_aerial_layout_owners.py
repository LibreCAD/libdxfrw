#!/usr/bin/env python3
"""Check decoded AC1024 aerial layout/source relationships; not a wire proof."""
import argparse, copy, hashlib, json, pathlib, subprocess, tempfile

SHA='edf22e187337e37d2083b26d6d00ce30ed78d2fd31d6bf0e9869902325ad3ab1'
def ref(value):
    if not isinstance(value,list) or len(value)<3: raise ValueError('missing decoded handle')
    return value[-1]
def verify(document):
    objects={ref(o['handle']):o for o in document['OBJECTS'] if 'handle' in o}
    def get(handle, kind):
        o=objects[handle]
        if o.get('object') != kind: raise ValueError('wrong object kind at %x' % handle)
        return o
    def require(value, expected, label):
        if value!=expected: raise ValueError(label)
    root=get(0x0c,'DICTIONARY');require(ref(root['items']['ACAD_LAYOUT']),0x1a,'root layout dictionary reference')
    d=get(0x1a,'DICTIONARY');require(ref(d['ownerhandle']),0x0c,'layout dictionary owner');require({k:ref(v) for k,v in d['items'].items()},{'Model':0x22,'Layout1':0x59,'Layout2':0x5e},'layout dictionary membership')
    for h,name,block in [(0x22,'Model',0x1f),(0x59,'Layout1',0x58),(0x5e,'Layout2',0x5d)]:
        o=get(h,'LAYOUT');require(o['layout_name'],name,'layout name');require(ref(o['ownerhandle']),0x1a,'layout owner');require(ref(o['block_header']),block,'layout block');require(ref(get(block,'BLOCK_HEADER')['layout']),h,'block layout backlink')
    require(ref(get(0x22,'LAYOUT')['active_viewport']),0x94,'model active viewport')
    v=get(0x242,'VIEW'); require(v['name'],'RenderView','view name');require(ref(v['sun']),0x24c,'view sun');require(ref(v['background']),0x261,'view background');require(ref(v['xdicobjhandle']),0x245,'view extension dictionary')
    ext=get(0x245,'DICTIONARY');require(ref(ext['ownerhandle']),0x242,'dictionary owner');require(ref(ext['items']['ADSK_XREC_VTRVIEWINFO']),0x246,'viewinfo membership')
    x=get(0x246,'XRECORD');require(ref(x['ownerhandle']),0x245,'xrecord owner');require([330,0x22] in x['xdata'],True,'xrecord layout reference')
    sun=get(0x24c,'SUN');require(ref(sun['ownerhandle']),0x246,'sun decoded owner');require(ref(get(0x261,'SKYLIGHT_BACKGROUND')['sunid']),0x24c,'background sun')
    return {'layouts':3,'view':'242','view_sun':'24c','sun_common_owner':'246','xrecord_owner':'245','xrecord_layout_reference':'22','view_background':'261','background_sun':'24c'}
def main():
    p=argparse.ArgumentParser();p.add_argument('drawing',type=pathlib.Path);p.add_argument('--dwgread',default='dwgread');a=p.parse_args()
    data=a.drawing.read_bytes()
    if hashlib.sha256(data).hexdigest()!=SHA:raise ValueError('drawing sha256 mismatch')
    with tempfile.TemporaryDirectory(prefix='p4d-aerial-') as t:
        out=pathlib.Path(t)/'decoded.json'
        subprocess.run([a.dwgread,'-O','JSON','-o',str(out),str(a.drawing)],check=True)
        document=json.loads(out.read_text())
    result=verify(document)
    # Decoded JSON mutations are checker controls, not physical DWG mutations.
    for handle,field in [(0x24c,'ownerhandle'),(0x242,'sun'),(0x22,'block_header')]:
        mutated=copy.deepcopy(document)
        target=next(x for x in mutated['OBJECTS'] if 'handle' in x and ref(x['handle'])==handle)
        target[field][-1]=0
        try:verify(mutated)
        except (ValueError,KeyError):pass
        else:raise ValueError('negative decoded-document control accepted')
    print(json.dumps({'sourceSha256':SHA,'observations':result,'decodedDocumentNegativeControls':3,'scope':'decoded source inventory only; not native or raw-wire qualification'},indent=2))
if __name__=='__main__':main()
