#!/usr/bin/env python3
"""Reproduce a bounded source inventory of generated AC1024 inline TABLECONTENT."""
import argparse
import hashlib
import json
from pathlib import Path

EXPECTED = {'src/drw_entities.cpp': '5e1ff9e3df0a67e465733c1bcf3d024c8ce80fb4c80c437f287be61a3d5cbf1b', 'src/drw_entities.h': '29ec772727f6296a88887af18c613b48332f05dfb2c38aa820b0c4ff4ac11fdc', 'src/drw_objects.h': '84191e1ef9fc001d50951d31a6f4c8d22b722c79ed562394ed92b4061fc28d41', 'src/drw_interface.h': 'd3764a4d504aa8c1ab6e47533cd7aaef98ee4e4cba69d6f4420f4a5942887eec', 'src/libdxfrw.cpp': 'bacd3ef904f4b2867374c31c68f1dbde471712996e722c2c62568039a75287c4', 'src/libdxfrw.h': 'e8e7bf2c0dbcf3c226fd0d9b7de5c46372877f6ffc4e741a2e0d8c78defadef0', 'src/intern/dwgreader.cpp': '14ed500013c934f93a0edeb48f33be71aca5572738f8eb1c11619e9d2f513fce', 'src/intern/dwgreader.h': 'd3b89c8b899f677cfe9d599cb8b807450c96d516a0e7a89e8fd92877a59e495f', 'src/intern/dwgbuffer.cpp': 'ab0a63478d8b67c9f84e3f8125b65091d2203b779f93106550145d51ce6ad41a', 'src/intern/dwgbuffer.h': '5fde3c1f63295561ce294a29f290ecc22d3f2a4cacd1d00ea940582d5f231c65', 'dwg2dxf/dx_iface.cpp': 'a84c3dcdd9df83c5e27017c94abbf37f551cc0e173fcc070807fe3168bdbc70a', 'dwg2dxf/dx_iface.h': 'ede1593ccad29560d6b935846c4d8a2055fe29f226cfa1bf256f8c7fbcf82b6e', 'tests/dwg_object_vectors_tests.cpp': 'da85473f7f69188d86f03b56634a1008de470b94ea74aceb202fc538f5988164', 'CMakeLists.txt': 'f2cc360e72b215209b3d7f84b1cf75104ff98f32d0cdd9c0e94368262109a10a'}

def locate(source, text):
    pos = source.find(text)
    if pos < 0:
        raise ValueError(f"source anchor absent: {text!r}")
    return source.count('\n', 0, pos) + 1

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[2])
    args = parser.parse_args()
    contents = {}
    for name, expected in EXPECTED.items():
        raw = (args.root / name).read_bytes()
        if hashlib.sha256(raw).hexdigest() != expected:
            raise ValueError(f'source/test SHA mismatch: {name}')
        contents[name] = raw.decode('utf-8')
    anchors = {
        'readerEntry': ('src/drw_entities.cpp', 'bool DRW_Table::parseDwgWithR21Profile('),
        'boundedContent': ('src/drw_entities.cpp', 'bool parseTableContent('),
        'rawOnlyAlternate': ('src/drw_entities.cpp', 'bool parseObservedAc1024TableContentForRawRetention('),
        'entityDispatch': ('src/intern/dwgreader.cpp', 'if (entryParse(e, buff, bs, ret, wantsLegacyGrid))'),
        'tableCallback': ('src/intern/dwgreader.cpp', 'output.appendValue(e, &DRW_Interface::addTable);'),
        'standaloneObjectBranch': ('src/intern/dwgreader.cpp', 'if (rn == "TABLECONTENT" ||'),
        'adapterCapture': ('dwg2dxf/dx_iface.h', 'void addTable(const DRW_Table& data) override'),
        'adapterOutput': ('dwg2dxf/dx_iface.cpp', 'void dx_iface::writeEntity(DRW_Entity* e)'),
        'tableWriter': ('src/libdxfrw.cpp', 'bool dxfRW::writeTableWithLegacySourcePresence('),
        'testCase': ('tests/dwg_object_vectors_tests.cpp', 'void testR2010EmbeddedTableContentVector('),
        'testRegistration': ('CMakeLists.txt', 'add_test(NAME libdxfrw_ac1024_table_content_spec_vectors'),
    }
    lines = {name: {'path': path, 'line': locate(contents[path], anchor)} for name, (path, anchor) in anchors.items()}
    entity = contents['src/drw_entities.cpp']
    test = contents['tests/dwg_object_vectors_tests.cpp']
    writer = contents['src/libdxfrw.cpp']
    required = [
        (entity, 'm_semanticContentComplete = parsedSemanticComplete'),
        (entity, 'TABLECONTENT semantic projection incomplete; optional tail rolled back'),
        (test, 'table.m_content.m_name == "TableName2010"'),
        (test, 'table.m_content.m_description == "Description2010"'),
        (test, 'AC1024 TABLE keeps the validated entity prefix but does not publish semantically incomplete TABLECONTENT'),
        (writer, '|| ent->m_content.m_name.size() != 0u'),
        (writer, '|| ent->m_content.m_description.size() != 0u'),
    ]
    for text, anchor in required:
        locate(text, anchor)
    print(json.dumps({'schema':'p5d-ac1024-inline-owner-inventory-v1', 'sourceSha256':EXPECTED,
        'owners':lines,
        'sourceComparison':'The generated complete vector has nonempty name and description; the selected DXF TABLE writer source explicitly refuses nonempty name or description. This is a source-gate comparison, not a runtime export test.',
        'limits':['Generated vector only; no physical producer source.', 'No full-file conversion, native [3,2] block attribute or output qualification.', 'Standalone TABLECONTENT object branch remains a separate profile.']}, indent=2))

if __name__ == '__main__':
    main()
