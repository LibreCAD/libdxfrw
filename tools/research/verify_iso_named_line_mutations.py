#!/usr/bin/env python3
"""Diagnostic-text and peer controls; these do not edit DWG or production state."""
import argparse
import contextlib
import hashlib
import importlib.util
import io
import json
import re
import tempfile
from pathlib import Path

if not __debug__:
    raise SystemExit('Run without optimization; this verifier uses assertions')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('source','trace','peer-json','peer-trace'):
        parser.add_argument('--'+name,required=True,type=Path)
    parser.add_argument('--foreign-source',type=Path)
    args=parser.parse_args()
    spec=importlib.util.spec_from_file_location('iso_line',Path(__file__).with_name('verify_iso_named_line_source.py'))
    verifier=importlib.util.module_from_spec(spec);spec.loader.exec_module(verifier)
    original=args.trace.read_text(errors='replace')
    rows=list(re.finditer(r'(ISO-LINE-FRAME handle=([0-9a-f]+) offset=\d+ size=\d+ handles=\d+ data=)([0-9a-f]+)',original))
    assert len(rows)==7
    selected={int(m.group(2),16):m for m in rows}; fixed=dict(verifier.FRAMES)
    def run(trace,peer=args.peer_json,peer_trace=args.peer_trace):
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                verifier.verify(args.source,trace,peer,peer_trace)
            return True
        except (AssertionError,ValueError,UnicodeError,IndexError,KeyError):
            return False
    with tempfile.TemporaryDirectory(prefix='iso-named-line-controls-') as directory:
        root=Path(directory)
        for name,handle,bit in (
            ('LINE owner role',0x2159,443),('LINE owner target',0x2159,466),
            ('LINE layer target',0x2159,482),('EED app target',0x2159,67),
            ('EED self target',0x2159,203),('duplicate selected block member',0x127,18255),
            ('missing selected block member',0x127,18279),
            ('block owner role',0x127,18160),('block control member target',1,73),
            ('APPID control member target',0x1b,177),('APPID source name',0x1fb,65)):
            m=selected[handle];raw=bytearray.fromhex(m.group(3));raw[bit//8]^=0x80>>(bit%8)
            changed=original[:m.start(3)]+raw.hex()+original[m.end(3):]
            path=root/'mutated.log';path.write_text(changed)
            meta=fixed[handle]
            verifier.FRAMES[handle]=(*meta[:3],hashlib.sha256(raw).hexdigest(),meta[4])
            try:
                assert not run(path),name
            finally:
                verifier.FRAMES[handle]=meta
            print('PASS: rejected',name)
        m=selected[0x2159];truncated=root/'truncated.log'
        truncated.write_text(original[:m.start(3)]+m.group(3)[:-2]+original[m.end(3):])
        assert not run(truncated);print('PASS: rejected truncated frame')
        duplicate=root/'duplicate.log';duplicate.write_text(original+'\n'+m.group(0)+'\n')
        assert not run(duplicate);print('PASS: rejected duplicate frame')
        changed_typed=original.replace('ISO-LINE-TYPED-EED code=1071 int=1', 'ISO-LINE-TYPED-EED code=1071 int=2', 1)
        assert changed_typed != original
        bad_typed=root/'typed.log';bad_typed.write_text(changed_typed)
        assert not run(bad_typed);print('PASS: rejected changed same-read typed EED')
        changed_map=original.replace('object map lastHandle= 0x2159 lastLoc= 48130','object map lastHandle= 0x2159 lastLoc= 48131',1)
        assert changed_map!=original
        bad_map=root/'map.log';bad_map.write_text(changed_map)
        assert not run(bad_map);print('PASS: rejected changed map offset')
        bad_peer=json.loads(args.peer_json.read_text())
        line=next(o for o in bad_peer['OBJECTS'] if o.get('handle',[0,0,0])[2]==0x2159)
        line['ownerhandle'][-1]=0x20a8
        peer=root/'peer.json';peer.write_text(json.dumps(bad_peer))
        assert not run(args.trace,peer);print('PASS: rejected changed peer owner')
        if args.foreign_source is not None:
            assert args.foreign_source.read_bytes() != args.source.read_bytes()
            rejected = False
            try:
                with contextlib.redirect_stdout(io.StringIO()):
                    verifier.verify(args.foreign_source,args.trace,args.peer_json,args.peer_trace)
            except AssertionError:
                rejected = True
            assert rejected, 'foreign source accepted'
            print('PASS: rejected foreign source by pinned source identity')
        assert run(args.trace);print('PASS: unchanged source evidence retry')

if __name__=='__main__':
    main()
