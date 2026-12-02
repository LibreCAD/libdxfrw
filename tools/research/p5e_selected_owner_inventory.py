#!/usr/bin/env python3
"""Reproduce the selected AC1021 P5-E TABLESTYLE/CELLSTYLEMAP owner inventory."""
import argparse,hashlib,json,subprocess
from pathlib import Path
if not __debug__: raise SystemExit('Run without Python optimization')
parser=argparse.ArgumentParser();parser.add_argument('--repo',type=Path,default=Path('/private/tmp/libdxfrw-pr106-candidate.8wkjTp/git'));parser.add_argument('--output',type=Path,default=Path('docs/research/p5e-selected-owner-inventory-2026-12-02.json'));args=parser.parse_args();root=args.repo.resolve();head='5f3835d3d5bc4550eedf3dd02c508a882b9746cc'
assert subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip()==head
for diff_args in (['diff','--quiet','--'],['diff','--cached','--quiet','--']):
 subprocess.run(['git','-C',str(root),*diff_args,'src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake'],check=True)
assert not subprocess.check_output(['git','-C',str(root),'ls-files','--others','--','src','dwg2dxf','tests','cmake','CMakeLists.txt','libdxfrw_sources.cmake'],text=True).strip(),'untracked or ignored relevant input'
tracked=subprocess.check_output(['git','-C',str(root),'ls-tree','-r','--name-only',head],text=True).splitlines()
for n,prefix,want in [('270',('src/','dwg2dxf/','cmake/'),'83d4e0d6c44484826848c51da80e341221f14935a139bbdbbc116fddf9937bef'),('791',('src/','dwg2dxf/','cmake/','tests/'),'179d683e33266f7bb1bf97612a6c71ed9b59853411ba7003553a185a3e26a7fb')]:
 selected=[x for x in tracked if x in {'CMakeLists.txt','libdxfrw_sources.cmake'} or x.startswith(prefix)]
 body=''.join(f'{x} {hashlib.sha256((root/x).read_bytes()).hexdigest()}\n' for x in selected).encode()
 assert len(selected)==int(n) and hashlib.sha256(body).hexdigest()==want,n
files={
'src/intern/dwgreader.cpp':'14ed500013c934f93a0edeb48f33be71aca5572738f8eb1c11619e9d2f513fce',
'src/drw_objects.cpp':'2130950a67a56f57029676c706a6d79d719508195d0962809ca717a26e4a24f5',
'src/drw_objects.h':'84191e1ef9fc001d50951d31a6f4c8d22b722c79ed562394ed92b4061fc28d41',
'src/libdxfrw.cpp':'285d31f07f0bcb5fb8ab3280a6c677795ee5f278136ad605305077cc0217c3b5',
'src/libdwgr.cpp':'221cb808fb75dc9bb6a2b1270b35ce8f8dd32156584dd0089b0b1d9512277f86',
'src/libdwgr.h':'07261c424b7afecde57bf3ac4de552a3a41255b4990bf25d3f641ef08c11323b',
'src/drw_interface.h':'d3764a4d504aa8c1ab6e47533cd7aaef98ee4e4cba69d6f4420f4a5942887eec',
'src/intern/dwgwriter15.cpp':'5ee655b6f9508d68ee5622eac0529fe7adcd449be4518839e7f5d04257908df2',
'src/intern/dwgwriter15.h':'8fd523baa520b42589baeb32c71c995a058b3ee0e32b350fd5c02e1cf2400788',
'src/intern/dwgwriter.h':'febfc7e26eded23fe6f132d8f10a2473cb609c476caa240e75ca4272010166a4',
'dwg2dxf/dx_iface.cpp':'a84c3dcdd9df83c5e27017c94abbf37f551cc0e173fcc070807fe3168bdbc70a',
'dwg2dxf/dx_iface.h':'ede1593ccad29560d6b935846c4d8a2055fe29f226cfa1bf256f8c7fbcf82b6e'}
text={}
for name,digest in files.items():
 b=(root/name).read_bytes();assert hashlib.sha256(b).hexdigest()==digest,name;text[name]=b.decode()
def bounded(path,start,end,need):
 s=text[path];i=s.index(start);j=s.index(end,i+len(start));chunk=s[i:j]
 for needle in need:assert needle in chunk,(path,start,needle)
 return {'file':path,'line':s.count('\n',0,i)+1,'anchor':start,'checks':need}
def locate(path,needle):
 s=text[path];i=s.index(needle);return {'file':path,'line':s.count('\n',0,i)+1,'anchor':needle}
owner={
'dictionary_dispatch':bounded('src/intern/dwgreader.cpp','case dwgObjType::DICTIONARY:','case dwgObjType::GROUP:', ['parseTableEntry(e)','publishValidatedCommonLinks(e)','hasCompleteDwgEntries()','intfa.addNamedObjectDictionary(e)','intfa.addDictionary(e)','intfa.addUnsupportedObject(makeRawObject(oType))']),
'table_style_dispatch':bounded('src/intern/dwgreader.cpp','if (rn == "TABLESTYLE"','if (rn == "TABLECONTENT"',['parseTableEntry(e)','intfa.addTableStyle(e)','m_typedPayloadValidated = true','intfa.addUnsupportedObject(raw)']),
'cell_map_dispatch':bounded('src/intern/dwgreader.cpp','if (rn == "CELLSTYLEMAP"','if (rn == "DIMASSOC"',['parseTableEntry(e)','intfa.addCellStyleMap(e)','m_typedPayloadValidated = true','isCellStyleMapRawOnlyProfile','intfa.addUnsupportedObject']),
'dictionary_reader':locate('src/drw_objects.cpp','bool DRW_Dictionary::parseDwgImpl('),
'table_style_reader':locate('src/drw_objects.cpp','bool DRW_TableStyle::parseDwg('),
'cell_map_reader':bounded('src/drw_objects.cpp','bool DRW_CellStyleMap::parseDwgImpl(','bool DRW_CellStyleMap::', ['DRW_TableEntry::parseDwg','resolveR2007StreamBounds','readTableStyleCellStyle(']),
'cell_nested_format':bounded('src/drw_objects.cpp','bool readTableStyleCellStyle(','bool readTableStyleCellStyleHandles(',['readTableStyleContentFormat(']),
'format_reader':locate('src/drw_objects.cpp','bool readTableStyleContentFormat('),
'format_model':locate('src/drw_objects.h','struct DRW_TableStyleContentFormat {'),
'dictionary_model':locate('src/drw_objects.h','class DRW_Dictionary : public DRW_TableEntry {'),
'style_model':locate('src/drw_objects.h','class DRW_TableStyle : public DRW_TableEntry {'),
'cell_model':locate('src/drw_objects.h','class DRW_CellStyleMap : public DRW_TableEntry {'),
'adapter_import':locate('dwg2dxf/dx_iface.cpp','bool dx_iface::fileImport('),
'cell_adapter_capture':locate('dwg2dxf/dx_iface.cpp','void dx_iface::addCellStyleMap('),
'style_adapter_capture':locate('dwg2dxf/dx_iface.cpp','void dx_iface::addTableStyle('),
'dictionary_adapter_capture':locate('dwg2dxf/dx_iface.cpp','void dx_iface::addDictionary('),
'extension_graph_validation':locate('dwg2dxf/dx_iface.cpp','CELLSTYLEMAP owner, identity, or canonical edge is ambiguous'),
'output_source_selector':bounded('dwg2dxf/dx_iface.cpp','// Keep immutable source/output bindings only for independently','// Freeze the exact AC1021 ModelDocViewStyle source profile', ['ACAD_TABLESTYLE','exactChildrenRoomGraph','handle == 0x7Fu','candidate.xDictHandle == 0x162u','cellStyleMaps.find(0x3C3F7u)','m_dwgTableStyleOutputSources.emplace','m_dwgTableStyleOutputSourceGeneration']),
'source_currentness':locate('dwg2dxf/dx_iface.cpp','bool dx_iface::hasUnchangedDwgTableStyleOutputSources() const noexcept'),
'staged_objects_inspection':locate('dwg2dxf/dx_iface.cpp','bool dx_iface::inspectDwgTableStylesOutput('),
'strict_read_preflight':locate('dwg2dxf/dx_iface.cpp','strict-complete conversion requires successful, complete DWG read disposition'),
'objects_writer_route':bounded('dwg2dxf/dx_iface.h','objectWritePhase = "TABLESTYLE records"','objectWritePhase = "detail-view style records"',['writeTableStyle(','writeCellStyleMap(','writeTableStyleRaw(','writeCellStyleMapRaw(']),
'dxf_dictionary_writer':locate('src/libdxfrw.cpp','bool dxfRW::writeDictionaryRecord('),
'dxf_style_writer':locate('src/libdxfrw.cpp','bool dxfRW::writeTableStyle('),
'dxf_cell_writer':locate('src/libdxfrw.cpp','bool dxfRW::writeCellStyleMap('),
'dwg_format_encoder':locate('src/drw_objects.cpp','void putCellStyleMapContentFormat('),
'dwg_style_encoder':locate('src/drw_objects.cpp','bool DRW_TableStyle::encodeDwg('),
'dwg_cell_encoder':locate('src/drw_objects.cpp','bool DRW_CellStyleMap::encodeDwg('),
'dwg_api_graph_transaction':bounded('src/libdwgr.cpp','bool dwgRW::writeTableStyleCellStyleMapGraph(','bool dwgRW::registerMaterialObjectClass(',['getVersion() != DRW::AC1021','extensionDictionary->parentHandle != tableStyleHandle','cellStyleMap->parentHandle != dictionaryHandle','canonicalKeyCount != 1','targetHandleCount != 1','writeObjectTransaction(','writeTableStyle(*tableStyle)','writeDictionary(*extensionDictionary)','writeCellStyleMap(*cellStyleMap)']),
'dwg_style_writer':bounded('src/intern/dwgwriter15.cpp','bool dwgWriter15::writeTableStyle(','bool dwgWriter15::emitCellStyleMapObject(',['prepareDwgCommonObjectState','prepareTableEntryEed','registerTableStyleObjectClass','emitTableStyleObject']),
'dwg_cell_writer':bounded('src/intern/dwgwriter15.cpp','bool dwgWriter15::writeCellStyleMap(','bool dwgWriter15::emitTableContentObject(',['m_version != DRW::AC1021','writeTypedObject(','registerCellStyleMapObjectClass','emitCellStyleMapObject']),
'dwg_class_registration':locate('src/intern/dwgwriter.h','bool registerCellStyleMapObjectClass(')
}
out={'schema':'p5-e-selected-owner-inventory-v1','head':head,'sourceSha256':'9c40870a93a299f9d0ddbc1b35da363e1cf2dbed112d7413423643182eb97142','files':files,'owners':owner,'limits':['Static text and anchor checks identify code locations and explicit references, not branch execution or complete graph/output proof.','Peer/callback observation, detached controls, strict refusal and producer-provenance limits remain in receipt.md.','Existing AC1021 child-room snapshot uses fixed handle roles and is not evidence that pool output passes.']}
p=args.output;p.write_text(json.dumps(out,indent=2)+'\n');print('PASS',p,hashlib.sha256(p.read_bytes()).hexdigest(),len(owner),'owner anchors')
