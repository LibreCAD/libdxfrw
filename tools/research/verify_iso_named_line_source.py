#!/usr/bin/env python3
"""Walk the selected ISO named-block LINE and same-read source frame graph.

This verifies the captured diagnostic, not production admission or output.
"""
import argparse
import hashlib
import importlib.util
import json
import re
import struct
import sys
from pathlib import Path

if not __debug__:
    raise SystemExit('Run without optimization; this verifier uses assertions')

spec = importlib.util.spec_from_file_location('iso_graph', Path(__file__).with_name('verify_iso_graph_source.py'))
graph = importlib.util.module_from_spec(spec)
spec.loader.exec_module(graph)
Bits = graph.Bits
FRAMES = {
    0x01: (4, 22, 134, 'd4fcbaa0aa75fbe432cb51f076e0091eddc9dd48d8a63e114a4b31e11687742a', '70C1'),
    0x04: (45041, 30, 102, '1e3f61f441a30d7de3860d6c43b39eb91976eb34fa5406d3a8624fab7b61cae3', '8B57'),
    0x10: (142, 12, 54, 'c16217c443cd107578ce141793069aae6d41dc8b43fe0f55507f11fa453f656e', '88FD'),
    0x1b: (232, 29, 190, '213261dcfdda62b5f49dae2ec6fb96cc7961faba55c5fe9827b093f3331efb0a', 'FDAC'),
    0x1fb: (267, 45, 28, '10b7629f27abb733770d77962a4bdbced8f0480d81ce3ac75806c48a776a8b5a', '7362'),
    0x127: (5304, 2634, 2912, '5f916e2ff2d589418a785c6a9b96aa47adac3f0e8188b05aec8eb2a930fdbb5d', 'F436'),
    0x2159: (48130, 61, 45, '84c4927d25a7321291bb0d7529f3041a5b538f45d75d2df5db41453de9a9341a', '0CBF'),
}


def prefix(data, bits, kind, ident, eed):
    end = 8 * len(data) - bits
    body = Bits(data, 0, end)
    selector = body.take(2)
    assert selector == 0 and body.take(8) == kind
    assert body.handle() == (0, 1 if ident < 256 else 2, ident)
    for app, raw in eed:
        assert body.short() == len(raw) and body.handle() == (5, 2, app)
        assert body.raw(len(raw)) == raw
    assert body.short() == 0
    return body, end


def tokens(data, end, base, expected, tail):
    r = Bits(data, end)
    for item in expected:
        assert r.handle(base) == item
    assert r.bits[r.pos:r.end] == tail


def crc_peer(text, offset, crc):
    pattern = (r'< Next object: [^\n]* @' + str(offset) + r'\n'
               r'(?:(?!< Next object:).)*?check_CRC ' + str(offset)
               + r'-\d+ = \d+: ' + crc + r' == ' + crc + r'\b')
    assert len(re.findall(pattern, text, re.S)) == 1


def candidate_frames(path):
    text = path.read_text(errors='strict')
    pattern = (r'^ISO-CANDIDATE-FRAME slot=(\d+) handle=([0-9a-fA-F]+) '
               r'ordinal=(\d+) offset=(\d+) space=(\d+) encoded=(\d+) '
               r'resolved=(\d+) dataBits=(\d+) handleBits=(\d+) size=(\d+) '
               r'data=([0-9a-f]*)$')
    rows = re.findall(pattern, text, re.M)
    assert len(rows) == len(FRAMES) == 7
    expected_order = [0x2159, 0x127, 0x01, 0x1fb, 0x1b, 0x04, 0x10]
    expected_ordinals = {0x2159: 253, 0x127: 110, 0x01: 0, 0x1fb: 116,
                         0x1b: 24, 0x04: 3, 0x10: 15}
    expected_types = {0x2159: (19, 19), 0x127: (49, 49), 0x01: (48, 48),
                      0x1fb: (67, 67), 0x1b: (66, 66), 0x04: (51, 51),
                      0x10: (50, 50)}
    result = {}
    for slot, row in enumerate(rows):
        (slot_text, handle_text, ordinal, offset, space, encoded, resolved,
         data_bits, handle_bits, size, encoded_body) = row
        handle = int(handle_text, 16)
        assert int(slot_text) == slot and handle == expected_order[slot]
        assert handle not in result
        data = bytes.fromhex(encoded_body)
        source_offset, body_bytes, expected_handle_bits, digest, _ = FRAMES[handle]
        assert (int(ordinal), int(offset), int(space), int(size), len(data)) == (
            expected_ordinals[handle], source_offset, 2, body_bytes, body_bytes)
        assert (int(encoded), int(resolved)) == expected_types[handle]
        assert int(handle_bits) == expected_handle_bits
        assert int(data_bits) == body_bytes * 8 - expected_handle_bits
        assert hashlib.sha256(data).hexdigest() == digest
        result[handle] = data
    return result


def verify(source, trace, peer_json, peer_trace, capture_dump=None):
    assert hashlib.sha256(source.read_bytes()).hexdigest() == graph.SOURCE_SHA
    text = trace.read_text(errors='replace')
    typed = ('ISO-LINE-TYPED handle=2159 owner=127 layer=4 role=5 eed=4 pending=0\n'
             'ISO-LINE-TYPED-EED code=1001 text=AcDbBlockRepETag\n'
             'ISO-LINE-TYPED-EED code=1070 int=1\n'
             'ISO-LINE-TYPED-EED code=1071 int=1\n'
             'ISO-LINE-TYPED-EED code=1005 text=2159\n')
    assert text.count(typed) == 1
    matches = re.findall(r'ISO-LINE-FRAME handle=([0-9a-f]+) offset=(\d+) size=(\d+) handles=(\d+) data=([0-9a-f]+)', text)
    assert len(matches) == len(FRAMES)
    source_frames = {}
    for handle_text, offset, size, bits, encoded in matches:
        handle = int(handle_text, 16)
        assert handle in FRAMES and handle not in source_frames
        data = bytes.fromhex(encoded)
        location, length, hbits, digest, _ = FRAMES[handle]
        assert (int(offset), int(size), int(bits), len(data)) == (location, length, hbits, length)
        assert hashlib.sha256(data).hexdigest() == digest
        source_frames[handle] = data
    frames = source_frames
    if capture_dump is not None:
        captured = candidate_frames(capture_dump)
        assert captured.keys() == source_frames.keys()
        # The candidate bytes are copied by the result callback after the
        # ordinary import. Requiring exact source-walk identity before the
        # field-level walk below binds every checked token to those copies.
        assert all(captured[handle] == source_frames[handle]
                   for handle in source_frames)
        frames = captured
    peer = json.loads(peer_json.read_text())
    handled = [x for x in peer['OBJECTS'] if 'handle' in x]
    objects = {x['handle'][2]: x for x in handled}
    assert len(objects) == len(handled) == 501
    independent_trace = peer_trace.read_text(errors='replace')
    source_map = [(int(h,16),int(offset)) for h,offset in re.findall(
        r'object map lastHandle=\s*0x([0-9a-fA-F]+) lastLoc=\s*(\d+)', text)]
    peer_map = [(int(h,16),int(ordinal)) for h,ordinal in re.findall(
        r'object_map\{([0-9a-fA-F]+)\}\s*=\s*(\d+)', independent_trace)]
    assert len(source_map) == len(peer_map) == 501
    assert len(set(h for h,_ in source_map)) == len(set(h for h,_ in peer_map)) == 501
    assert [h for h,_ in source_map] == [h for h,_ in peer_map]
    assert [i for _,i in peer_map] == list(range(501))
    ordinals = {1:0, 4:3, 0x10:15, 0x1b:24, 0x127:110, 0x1fb:116, 0x2159:253}
    for handle, ordinal in ordinals.items():
        offset, _, _, _, crc = FRAMES[handle]
        assert source_map[ordinal] == (handle,offset)
        crc_peer(independent_trace, offset, crc)
    def obj(h, kind):
        o = objects[h]
        assert o.get('object', o.get('entity')) == kind
        return o
    line = obj(0x2159, 'LINE'); block = obj(0x127, 'BLOCK_HEADER')
    block_control = obj(1, 'BLOCK_CONTROL'); app = obj(0x1fb, 'APPID')
    app_control = obj(0x1b, 'APPID_CONTROL')
    layer = obj(4, 'LAYER'); layer_control = obj(0x10, 'LAYER_CONTROL')
    absolute = lambda h: h[-1]
    assert block['name'] == 'Title_Block-ISO' and app['name'] == 'AcDbBlockRepETag' and layer['name'] == '0'
    assert absolute(line['ownerhandle']) == 0x127 and absolute(line['layer']) == 4
    assert absolute(block['ownerhandle']) == 1 and absolute(block['xdicobjhandle']) == 0x21cd
    extension = obj(0x21cd, 'DICTIONARY')
    assert absolute(extension['ownerhandle']) == 0x127
    assert {k:absolute(v) for k,v in extension['items'].items()} == {
        'ACAD_ENHANCEDBLOCK':0x21ce, 'ACAD_SORTENTS':0x21d3,
        'AcDbDynamicBlockRoundTripPurgePreventer':0x21d9}
    assert absolute(app['ownerhandle']) == 0x1b and absolute(layer['ownerhandle']) == 0x10
    assert [absolute(x) for x in layer_control['entries']] == [4]
    assert [absolute(x) for x in block_control['entries']] == [0x127,0x20a8,0,0,0x225b]
    assert block_control['model_space'] == [3,1,2,2] and block_control['paper_space'] == [3,1,12,12]
    assert [absolute(x) for x in app_control['entries']] == [0x1c,0xe9,0x18b,0x1f8,0x1f9,0x1fb,0x279,0x930]
    members = [absolute(x) for x in block['entities']]
    assert members == list(range(0x2158, 0x21cd)) and len(set(members)) == 117
    assert sum(absolute(e) == 0x2159 for o in objects.values() if o.get('object') == 'BLOCK_HEADER' for e in o.get('entities', [])) == 1
    assert all(absolute(objects[h]['ownerhandle']) == 0x127 for h in members)
    assert line['eed'][0]['handle'][-1] == 0x1fb
    assert [(e['code'], e['value'][-1] if isinstance(e['value'], list) else e['value']) for e in line['eed']] == [(70,1),(71,1),(5,0x2159)]

    # The graph walker uses its own diagnostic labels; bind those exact bodies
    # to the selected LAYER/control frames from this read before invoking it.
    graph_rows = re.findall(r'ISO-GRAPH-FRAME handle=([0-9a-f]+) offset=(\d+) size=(\d+) handles=(\d+) data=([0-9a-f]+)', text)
    for handle in (4, 0x10):
        matching = [row for row in graph_rows if int(row[0],16) == handle]
        assert len(matching) == 1 and bytes.fromhex(matching[0][4]) == frames[handle]
    # The earlier walk also checks selected LAYER/control extension state;
    # it does not cover the named BLOCK_HEADER's extension graph.
    saved_argv = sys.argv
    try:
        sys.argv = [str(spec.origin), '--source', str(source), '--trace', str(trace), '--peer-json', str(peer_json)]
        graph.main()
    finally:
        sys.argv = saved_argv

    for ident, kind, count, expected in (
        (1, 48, 5, [(4,0,0),(2,2,0x127),(2,2,0x20a8),(2,0,0),(2,0,0),(2,2,0x225b),(3,1,2),(3,1,0xc)]),
        (0x1b, 66, 8, [(4,0,0),(2,1,0x1c),(2,1,0xe9),(2,2,0x18b),(2,2,0x1f8),(2,2,0x1f9),(2,2,0x1fb),(2,2,0x279),(2,2,0x930)])):
        data=frames[ident]; body,end=prefix(data,FRAMES[ident][2],kind,ident,[])
        assert body.long() == 0 and body.take(1) == 1 and body.long() == count
        assert body.take(1) == 0 and body.pos == end
        tokens(data,end,ident,expected,'111111')
    data=frames[0x1fb]; body,end=prefix(data,FRAMES[0x1fb][2],67,0x1fb,[])
    assert body.long() == 0 and body.take(1) == 1 and body.short() == 0 and body.take(8) == 0
    names=graph.text_stream(data,end)
    assert body.pos == names.pos and names.text() == 'AcDbBlockRepETag' and names.pos == names.end
    tokens(data,end,0x1fb,[(4,1,0x1b),(5,0,0)],'1111')

    name=b'\x00\x0f\x00'+ 'Title_Block-ISO'.encode('utf-16le')
    guid=b'\x00\x26\x00'+'{330038F2-02C3-41DE-95B5-7EEA7C81580B}'.encode('utf-16le')
    data=frames[0x127]; body,end=prefix(data,FRAMES[0x127][2],49,0x127,[(0x1f8,name),(0x1f9,guid),(0x1fb,bytes.fromhex('4601004785000000'))])
    assert body.long() == 0 and body.take(1) == 0 and body.short() == 0
    assert [body.take(1) for _ in range(5)] == [0]*5
    assert body.long() == 117 and [body.double() for _ in range(3)] == [0.0]*3
    assert body.take(8) == 0 and body.long() == 2088
    preview=body.raw(2088)
    assert preview.hex().upper() == block['preview'].upper()
    assert hashlib.sha256(preview).hexdigest() == '29ae0eca6a21524edf193a0be8bfcf03deb498e0035537f78f8d4262bf8d5243'
    assert body.short() == 4 and body.take(1) == 1 and body.take(8) == 0
    names=graph.text_stream(data,end)
    assert body.pos == names.pos and [names.text(),names.text(),names.text()] == ['Title_Block-ISO','',''] and names.pos == names.end
    expected=[(4,1,1),(3,2,0x21cd),(5,0,0),(3,2,0x128)]
    expected += [(3,2,h) for h in members] + [(3,2,0x129),(5,0,0)]
    tokens(data,end,0x127,expected,'')

    data=frames[0x2159]; body,end=prefix(data,FRAMES[0x2159][2],19,0x2159,[(0x1fb,bytes.fromhex('4601004701000000050000000000002159'))])
    assert body.take(1) == 0 and body.take(2) == 0 and body.long() == 0 and body.take(1) == 1
    assert body.short() == 256 and body.double() == 1.0
    assert [body.take(2) for _ in range(3)] == [0,0,0] and body.take(8) == 0
    assert [body.take(1) for _ in range(3)] == [0,0,0] and body.short() == 0 and body.take(8) == 29
    assert body.take(1) == 1
    rd=lambda: struct.unpack('<d',body.raw(8))[0]
    x=rd(); assert body.take(2) == 3; end_x=rd()
    y=rd(); assert body.take(2) == 0; end_y=y
    assert [x,y,0] == line['start'] and [end_x,end_y,0] == line['end']
    assert body.take(1) == 1 and body.take(1) == 1 and body.take(1) == 0 and body.pos == end
    tokens(data,end,0x2159,[(4,2,0x127),(5,1,4)],'11111')
    print('PASS: 7 selected source frames, complete controls and 117-member block, named LINE/EED/APPID/LAYER and peer CRCs')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('source','trace','peer-json','peer-trace'):
        parser.add_argument('--'+name, required=True,type=Path)
    parser.add_argument('--candidate-dump', type=Path,
                        help='machine-readable frame bytes emitted by the integrated read-only candidate test')
    args=parser.parse_args()
    verify(args.source,args.trace,args.peer_json,args.peer_trace,
           args.candidate_dump)

if __name__=='__main__':
    main()
