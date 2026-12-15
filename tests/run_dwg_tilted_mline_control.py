#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate and independently verify ODA tilted-plane MLINE DWG controls."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import tempfile
import struct
import sys

sys.dont_write_bytecode = True
from run_dwg_large_ltype_control import Bits, crc16, frame


def author(source, destination):
    lines = source.read_text(encoding='utf-8').splitlines()
    if len(lines) % 2:
        raise ValueError('odd group/value count')
    pairs = [(int(lines[i]), lines[i + 1]) for i in range(0, len(lines), 2)]

    def locate(sequence, start=0):
        matches = [i for i in range(start, len(pairs) - len(sequence) + 1)
                   if pairs[i:i+len(sequence)] == sequence]
        if len(matches) != 1:
            raise ValueError(f'expected unique {sequence}, got {len(matches)}')
        return matches[0]

    seed = locate([(9, '$HANDSEED')])
    if pairs[seed + 1][0] != 5:
        raise ValueError('missing handle seed')
    pairs[seed + 1] = (5, '46')
    t = 1 / math.sqrt(29)
    dx, dz = 5 * t, 2 * t
    mline = [(0,'MLINE'),(5,'42'),(330,'1'),(100,'AcDbEntity'),(8,'0'),
             (100,'AcDbMline'),(2,'Standard'),(340,'41'),(40,'1.0'),
             (70,'0'),(71,'1'),(72,'3'),(73,'2'),(10,'0'),(20,'0'),(30,'0'),
             (210,'0'),(220,'1'),(230,'0')]
    vertices = [((0, 0, 0), (dx, 0, dz), (dz, 0, -dx), -1.0),
                ((10, 0, 4), (dx, 0, -dz), (0, 0, -1), -math.sqrt(29)/5),
                ((15, 0, 2), (dx, 0, -dz), (-dz, 0, -dx), -1.0)]
    for point, direction, miter, lower in vertices:
        for code, values in ((11, point), (12, direction), (13, miter)):
            mline.extend((code + i*10, repr(float(value))) for i,value in enumerate(values))
        mline.extend([(74,'2'),(41,'0'),(41,'0'),(75,'0'),
                      (74,'2'),(41,repr(lower)),(41,'0'),(75,'0')])
    line = [(0,'LINE'),(5,'43'),(330,'1'),(100,'AcDbEntity'),(8,'0'),
            (100,'AcDbLine'),(10,'30'),(20,'0'),(30,'0'),(11,'40'),(21,'0'),(31,'0')]
    ent = locate([(0,'SECTION'),(2,'ENTITIES')])
    end = next(i for i in range(ent+2,len(pairs)) if pairs[i] == (0,'ENDSEC'))
    pairs[ent+2:end] = mline + line
    eof = locate([(0,'EOF')])
    objects = [(0,'SECTION'),(2,'OBJECTS'),
      (0,'DICTIONARY'),(5,'45'),(330,'0'),(100,'AcDbDictionary'),(281,'1'),
      (3,'ACAD_MLINESTYLE'),(350,'44'),
      (0,'DICTIONARY'),(5,'44'),(330,'45'),(100,'AcDbDictionary'),(281,'1'),
      (3,'Standard'),(350,'41'),
      (0,'MLINESTYLE'),(5,'41'),(330,'44'),(100,'AcDbMlineStyle'),(2,'Standard'),
      (70,'0'),(3,''),(62,'256'),(51,'90.0'),(52,'90.0'),(71,'2'),
      (49,'0.5'),(62,'256'),(6,'BYLAYER'),(49,'-0.5'),(62,'256'),(6,'BYLAYER'),
      (0,'ENDSEC')]
    pairs[eof:eof] = objects
    with destination.open('w',encoding='utf-8',newline='\n') as f:
        f.write(''.join(f'{code:3d}\n{value}\n' for code,value in pairs))



def author_distinct(source, destination):
    """Locally authored two-LTYPE profile; no producer files redistributed."""
    author(source, destination)
    lines = destination.read_text(encoding='utf-8').splitlines()
    if len(lines) % 2:
        raise ValueError('odd group/value count')
    pairs = [(int(lines[i]), lines[i + 1]) for i in range(0, len(lines), 2)]
    def unique(sequence):
        positions = [i for i in range(len(pairs) - len(sequence) + 1)
                     if pairs[i:i + len(sequence)] == sequence]
        if len(positions) != 1:
            raise ValueError(f'expected unique {sequence}, got {len(positions)}')
        return positions[0]
    seed = unique([(9, '$HANDSEED'), (5, '46')])
    pairs[seed + 1] = (5, '51')
    table = unique([(0, 'TABLE'), (2, 'LTYPE'), (70, '1')])
    pairs[table + 2] = (70, '2')
    end = next(i for i in range(table + 3, len(pairs)) if pairs[i] == (0, 'ENDTAB'))
    pairs[end:end] = [(0,'LTYPE'),(5,'47'),(100,'AcDbSymbolTableRecord'),
                      (100,'AcDbLinetypeTableRecord'),(2,'DASHED'),(70,'0'),
                      (3,'Dashed'),(72,'65'),(73,'2'),(40,'0.75'),
                      (49,'0.5'),(74,'0'),(49,'-0.25'),(74,'0')]
    style = unique([(0,'MLINESTYLE'),(5,'41')])
    style_end = next(i for i in range(style + 1, len(pairs)) if pairs[i][0] == 0)
    elements = [i for i in range(style, style_end) if pairs[i] == (6, 'BYLAYER')]
    if len(elements) != 2:
        raise ValueError('expected two style element linetypes')
    pairs[elements[0]] = (6, 'CONTINUOUS')
    pairs[elements[1]] = (6, 'DASHED')
    destination.write_text(''.join(f'{code:3d}\n{value}\n' for code, value in pairs),
                           encoding='utf-8', newline='\n')


def verify(path, expected_version, distinct=False):
    data = json.loads(path.read_text(encoding='utf-8'))
    if data['FILEHEADER']['version'] != expected_version:
        raise ValueError('wrong DWG version')
    rows = data['OBJECTS']

    def one(predicate):
        result = [row for row in rows if predicate(row)]
        if len(result) != 1:
            raise ValueError('missing or duplicate selected object')
        return result[0]

    def object_with_handle(handle):
        return one(lambda row: isinstance(row.get('handle'), list)
                   and row['handle'][-1] == handle)

    def token(reference, role, value):
        return (isinstance(reference, list) and len(reference) >= 3
                and reference[0] == role and reference[-1] == value)

    def vector(actual, wanted):
        return len(actual) == len(wanted) and all(
            math.isclose(a, b, rel_tol=1e-11, abs_tol=1e-11)
            for a, b in zip(actual, wanted))

    mline, style, line, dictionary, root = (
        object_with_handle(x) for x in (0x42, 0x41, 0x43, 0x44, 0x45))
    if (mline.get('entity') != 'MLINE' or mline.get('entmode') != 2
            or not token(mline.get('mlinestyle'), 5, 0x41)
            or not vector(mline['base_point'], (0, 0, 0))
            or not vector(mline['extrusion'], (0, 1, 0))
            or style.get('object') != 'MLINESTYLE'
            or style.get('name', '').upper() != 'STANDARD'
            or not token(style.get('ownerhandle'), 4, 0x44)
            or dictionary.get('object') != 'DICTIONARY'
            or not token(dictionary.get('ownerhandle'), 4, 0x45)
            or not token(dictionary.get('items', {}).get('Standard'), 2, 0x41)
            or root.get('object') != 'DICTIONARY'
            or not token(root.get('items', {}).get('ACAD_MLINESTYLE'), 2, 0x44)
            or line.get('entity') != 'LINE' or line.get('entmode') != 2):
        raise ValueError('MLINE style / dictionary / entity graph mismatch')
    model = one(lambda row: row.get('object') == 'BLOCK_HEADER'
                and row.get('name') == '*Model_Space')
    members = [ref[-1] for ref in model['entities']]
    if members.count(0x42) != 1 or members.count(0x43) != 1:
        raise ValueError('modelspace membership mismatch')
    if len(style['lines']) != 2 or not vector([x['offset'] for x in style['lines']], (0.5, -0.5)):
        raise ValueError('MLINESTYLE element offsets mismatch')
    if expected_version=='AC1032':
        wanted = ((0x20, 'CONTINUOUS'), (0x47, 'DASHED')) if distinct else ((0x20, 'CONTINUOUS'),)
        control_id = 0x51 if distinct else 0x46
        control = object_with_handle(control_id)
        entries = control.get('entries', [])
        if control.get('object') != 'LTYPE_CONTROL':
            raise ValueError('AC1032 missing LTYPE control')
        for handle, name in wanted:
            target = object_with_handle(handle)
            if (target.get('object') != 'LTYPE' or target.get('name', '').upper() != name
                    or not token(target.get('ownerhandle'), 4, control_id)
                    or sum(token(x, 2, handle) for x in entries) != 1):
                raise ValueError('AC1032 style LTYPE target or control membership mismatch')
        expected = (0x20, 0x47) if distinct else (0x20, 0x20)
        if not all(token(element.get('lt_ltype'), 5, handle)
                   for element, handle in zip(style['lines'], expected)):
            raise ValueError('AC1032 style element references differ')
    t = 1 / math.sqrt(29)
    dx, dz = 5*t, 2*t
    expected = [((0,0,0),(dx,0,dz),(dz,0,-dx),-1),
                ((10,0,4),(dx,0,-dz),(0,0,-1),-math.sqrt(29)/5),
                ((15,0,2),(dx,0,-dz),(-dz,0,-dx),-1)]
    if len(mline['verts']) != len(expected):
        raise ValueError('wrong MLINE vertex count')
    for actual, (position, direction, miter, lower) in zip(mline['verts'], expected):
        if (not vector(actual['vertex'], position)
                or not vector(actual['vertex_direction'], direction)
                or not vector(actual['miter_direction'], miter)
                or len(actual['lines']) != 2
                or not vector(actual['lines'][0]['segparms'], (0, 0))
                or not vector(actual['lines'][1]['segparms'], (lower, 0))
                or any(element['areafillparms'] for element in actual['lines'])):
            raise ValueError('MLINE vertex, direction, miter or parameters mismatch')
    print(f'{expected_version}: role-5 MLINESTYLE edge, source graph, tilted vertices and all parameters verified')



def verify_ac1027_frames(observed, objects, version="AC1027"):
    # Frame CRC and handle walk are independent; OBJECTS decompression comes
    # from libdxfrw. Handles apply only to this locally authored ODA profile.
    rows=json.loads(observed.read_text(encoding='utf-8'))['OBJECTS']
    def row(handle, kind, expected):
        found=[x for x in rows if x.get(kind)==expected
               and isinstance(x.get('handle'),list) and x['handle'][-1]==handle]
        if len(found)!=1: raise ValueError('missing or duplicate selected AC1027 frame')
        return found[0]
    data=objects.read_bytes()
    line_row=row(0x42,'entity','MLINE')
    style_row=row(0x41,'object','MLINESTYLE')
    ltype_row=row(0x20,'object','LTYPE') if version=='AC1032' else None
    def check(raw):
        line=frame(raw,line_row,47)
        style=frame(raw,style_row,73)
        line_bits=Bits(line['body']); line_bits.pos=line['handleStart']
        layer,style_ref=line_bits.handle(),line_bits.handle()
        if ((layer['role'],layer['width'],layer['value'])!=(5,1,0x21)
                or (style_ref['role'],style_ref['width'],style_ref['value'])!=(5,1,0x41)
                or set(line_bits.bits[line_bits.pos:])-{'0'}):
            raise ValueError('AC1027 physical MLINE layer/style references differ')
        style_bits=Bits(style['body']); style_bits.pos=style['handleStart']
        owner=style_bits.handle()
        if (owner['role'],owner['width'],owner['value'])!=(4,1,0x44):
            raise ValueError('physical MLINESTYLE owner differs')
        linetypes=[]; target=None; target_owner=None
        if version=='AC1032':
            linetypes=[style_bits.handle(),style_bits.handle()]
            if any((x['role'],x['width'],x['value'])!=(5,1,0x20) for x in linetypes):
                raise ValueError('AC1032 MLINESTYLE linetype handles differ')
            target=frame(raw,ltype_row,57)
            target_bits=Bits(target['body']); target_bits.pos=target['handleStart']
            target_owner=target_bits.handle()
            if (target_owner['role'],target_owner['width'],target_owner['value'])!=(4,1,0x46):
                raise ValueError('AC1032 target LTYPE owner differs')
        if set(style_bits.bits[style_bits.pos:])-{'0'}:
            raise ValueError('MLINESTYLE handle padding differs')
        return line,style,style_ref,owner,linetypes,target,target_owner
    line,style,style_ref,owner,linetypes,target,target_owner=check(data)
    # Mutate only the extracted test buffer. Reseal the independently computed
    # frame CRC for role/target mutations so the role checks, not just CRC,
    # must reject them; an unrepaired stored CRC is tested separately.
    mutations=[(line,style_ref['start']+3), (line,style_ref['end']-1),
               (style,owner['start']+3)]
    if version=='AC1032':
        for linetype in linetypes:
            mutations.extend([(style,linetype['start']+3),(style,linetype['end']-1)])
        mutations.extend([(target,target_owner['start']+3),(target,target_owner['end']-1)])
    for selected, bit in mutations:
        bad=bytearray(data)
        absolute=selected['bodyStart']*8+bit
        bad[absolute//8]^=1 << (7-absolute%8)
        crc=crc16(bad[selected['offset']:selected['crcOffset']])
        bad[selected['crcOffset']:selected['crcOffset']+2]=crc.to_bytes(2,'little')
        try: check(bad)
        except ValueError: pass
        else: raise ValueError('AC1027 resealed wrong role/target was accepted')
    bad=bytearray(data);bad[style['crcOffset']]^=1
    try: check(bad)
    except ValueError: pass
    else: raise ValueError('AC1027 corrupted style CRC was accepted')
    if target is not None:
        bad=bytearray(data);bad[target['crcOffset']]^=1
        try: check(bad)
        except ValueError: pass
        else: raise ValueError('AC1032 corrupted target LTYPE CRC was accepted')
    print(f'{version}: independent MLINE/MLINESTYLE frame CRC and physical H roles verified; libdxfrw decompression')


def verify_distinct_frames(observed, objects):
    """Walk selected AC1032 roles and CRCs independently of library parsing.

    Only OBJECTS decompression is from libdxfrw; all mutations are in this
    decoded scratch buffer, not independently resealed whole DWG files.
    """
    document = json.loads(observed.read_text(encoding='utf-8'))
    rows = document['OBJECTS']
    def row(handle, kind, name):
        matches = [item for item in rows if item.get(kind) == name
                   and isinstance(item.get('handle'), list)
                   and item['handle'][-1] == handle]
        if len(matches) != 1:
            raise ValueError(f'missing or duplicate {name} {handle:x}')
        return matches[0]
    style_row = row(0x41, 'object', 'MLINESTYLE')
    control_row = row(0x51, 'object', 'LTYPE_CONTROL')
    targets = [(row(0x20, 'object', 'LTYPE'), 'CONTINUOUS'),
               (row(0x47, 'object', 'LTYPE'), 'DASHED')]
    data = objects.read_bytes()
    def triple(token):
        return token['role'], token['width'], token['value']
    def check(raw):
        style = frame(raw, style_row, 73)
        control = frame(raw, control_row, 56)
        style_bits = Bits(style['body']); style_bits.pos = style['handleStart']
        style_owner = style_bits.handle()
        refs = [style_bits.handle(), style_bits.handle()]
        if (triple(style_owner) != (4,1,0x44)
                or [triple(x) for x in refs] != [(5,1,0x20),(5,1,0x47)]
                or not 0 <= len(style_bits.bits)-style_bits.pos < 8
                or set(style_bits.bits[style_bits.pos:]) - {'0'}):
            raise ValueError('distinct MLINESTYLE physical owner/targets')
        control_bits = Bits(control['body']); control_bits.pos = control['afterSelf']
        if (control_bits.compact(2) != 0 or control_bits.compact(4) != 0
                or control_bits.take(1) != 1 or control_bits.take(1) != 0
                or control_bits.compact(4) != 2
                or control_bits.pos + 1 != control['handleStart']
                or control_bits.take(1) != 0):
            raise ValueError('distinct LTYPE_CONTROL physical count/header')
        owner = control_bits.handle()
        members = [control_bits.handle(), control_bits.handle()]
        special = [control_bits.handle(), control_bits.handle()]
        if (triple(owner) != (4,0,0)
                or [triple(x) for x in members] != [(2,1,0x20),(2,1,0x47)]
                or [triple(x) for x in special] != [(3,1,0x54),(3,1,0x55)]
                or not 0 <= len(control_bits.bits)-control_bits.pos < 8
                or set(control_bits.bits[control_bits.pos:]) - {'0'}):
            raise ValueError('distinct LTYPE_CONTROL physical membership')
        walked = []
        for entry, expected_name in targets:
            target = frame(raw, entry, 57)
            end = target['handleStart']
            bits = Bits(target['body'])
            if end != entry['bitsize'] or end < 17 or bits.bits[end-1] != '1':
                raise ValueError('LTYPE physical string boundary')
            bits.pos = end-17
            string_bits = bits.little(2)
            if not 0 < string_bits < 0x8000 or end-17 < string_bits:
                raise ValueError('LTYPE physical string length')
            bits.pos = end-17-string_bits
            count = bits.compact(2)
            if count > 1024 or bits.pos + count*16 > end-17:
                raise ValueError('LTYPE physical name length')
            name = ''.join(chr(bits.little(2)) for _ in range(count)).rstrip('\0')
            if name != expected_name or name != entry.get('name'):
                raise ValueError('LTYPE physical name')
            bits.pos = end
            target_owner = bits.handle()
            if triple(target_owner) != (4,1,0x51):
                raise ValueError('LTYPE physical owner')
            walked.append((target,target_owner))
        return style,style_owner,refs,control,members,walked
    style, style_owner, refs, control, members, walked = check(data)
    # Each resealed mutation must fail role/target checks, not merely CRC.
    mutations = [(style, style_owner['start']+3), (style, style_owner['end']-1)]
    for token in refs:
        mutations.extend([(style,token['start']+3),(style,token['end']-1)])
    for token in members:
        mutations.extend([(control,token['start']+3),(control,token['end']-1)])
    for target, owner in walked:
        mutations.extend([(target,owner['start']+3),(target,owner['end']-1)])
    for selected, bit in mutations:
        bad = bytearray(data); absolute = selected['bodyStart']*8+bit
        bad[absolute//8] ^= 1 << (7-absolute%8)
        bad[selected['crcOffset']:selected['crcOffset']+2] = crc16(
            bad[selected['offset']:selected['crcOffset']]).to_bytes(2,'little')
        try: check(bad)
        except ValueError: pass
        else: raise ValueError('distinct resealed role/target mutation accepted')
        check(data)
    for selected in [style, control] + [target for target, _ in walked]:
        bad=bytearray(data); bad[selected['crcOffset']] ^= 1
        try: check(bad)
        except ValueError: pass
        else: raise ValueError('distinct corrupted frame CRC accepted')
        check(data)
    print('AC1032 distinct LTYPEs: independent physical CRC, style targets, control membership, names and owners verified; libdxfrw decompression')


def author_five(source, destination):
    # Extend the locally authored two-element fixture without third-party DXF
    # tooling. ODA may sort the style's offsets when writing the DWG.
    author(source, destination)
    lines=destination.read_text(encoding='utf-8').splitlines()
    pairs=[(int(lines[i]),lines[i+1]) for i in range(0,len(lines),2)]
    start=pairs.index((0,'MLINE'))
    end=next(i for i in range(start+1,len(pairs)) if pairs[i][0]==0)
    entity=[(code,'5' if code==73 else value) for code,value in pairs[start:end]]
    fills=[i for i,(code,_) in enumerate(entity) if code==75]
    if len(fills)!=6: raise ValueError('unexpected two-element MLINE source')
    for index in reversed([fills[1],fills[3],fills[5]]):
        entity[index+1:index+1]=[(74,'2'),(41,'0'),(41,'0'),(75,'0')]*3
    pairs[start:end]=entity
    start=pairs.index((0,'MLINESTYLE'))
    end=next(i for i in range(start+1,len(pairs)) if pairs[i][0]==0)
    style=[(code,'5' if code==71 else value) for code,value in pairs[start:end]]
    for offset in ('1.5','2','2.5'):
        style.extend([(49,offset),(62,'256'),(6,'BYLAYER')])
    pairs[start:end]=style
    destination.write_text(''.join(f'{code:3d}\n{value}\n' for code,value in pairs),encoding='utf-8')


def verify_five_ac1032(observed, objects):
    """Validate one ODA AC1032 profile; decompression uses libdxfrw.

    Frame decoding, handle walks and CRCs are independent. Mutations affect
    the extracted decoded buffer only, never an independently produced DWG.
    """
    doc = json.loads(observed.read_text(encoding='utf-8'))
    if doc['FILEHEADER']['version'] != 'AC1032':
        raise ValueError('wrong five-element producer version')
    rows = doc['OBJECTS']
    def row(handle, kind, name):
        found = [item for item in rows if item.get(kind) == name
                 and item.get('handle', [])[-1:] == [handle]]
        if len(found) != 1:
            raise ValueError(f'missing/duplicate {name} {handle:x}')
        return found[0]
    line = row(0x42, 'entity', 'MLINE')
    style = row(0x41, 'object', 'MLINESTYLE')
    target = row(0x20, 'object', 'LTYPE')
    control = row(0x46, 'object', 'LTYPE_CONTROL')
    dictionary = row(0x44, 'object', 'DICTIONARY')
    model = row(1, 'object', 'BLOCK_HEADER')
    if (line.get('entmode') != 2 or model.get('name') != '*Model_Space'
            or sum(ref[-1] == 0x42 for ref in model.get('entities', [])) != 1
            or style.get('ownerhandle', [None])[-1] != 0x44
            or dictionary.get('items', {}).get('Standard', [None])[-1] != 0x41
            or style.get('name') != 'Standard'
            or [item.get('offset') for item in style['lines']] != [2.5, 2., 1.5, .5, -.5]
            or any(item.get('lt_ltype', [None])[0] != 5
                   or item.get('lt_ltype', [None])[-1] != 0x20 for item in style['lines'])
            or target.get('name') != 'CONTINUOUS'
            or target.get('ownerhandle', [None])[-1] != 0x46
            or len([item for item in control.get('entries', [])
                    if item[0] == 2 and item[-1] == 0x20]) != 1):
        raise ValueError('five-element independent semantic/ownership mismatch')
    data = objects.read_bytes()
    def triple(token):
        return token['role'], token['width'], token['value']
    def take_handles(selected, count, padding=True):
        bits = Bits(selected['body']); bits.pos = selected['handleStart']
        handles = [bits.handle() for _ in range(count)]
        if padding and (not 0 <= len(bits.bits)-bits.pos < 8
                        or set(bits.bits[bits.pos:]) - {'0'}):
            raise ValueError('unexpected trailing handle bits')
        return handles
    def check(raw):
        frames = [frame(raw,line,47), frame(raw,style,73),
                  frame(raw,target,57), frame(raw,control,56)]
        lf,sf,tf,cf = frames
        line_h = take_handles(lf,2)
        style_h = take_handles(sf,6)
        target_h = take_handles(tf,1,False)
        control_h = take_handles(cf,4)
        if ([triple(h) for h in line_h] != [(5,1,0x21),(5,1,0x41)]
                or [triple(h) for h in style_h] != [(4,1,0x44)] + [(5,1,0x20)]*5
                or [triple(h) for h in target_h] != [(4,1,0x46)]
                or [triple(h) for h in control_h] != [(4,0,0),(2,1,0x20),(3,1,0x49),(3,1,0x4a)]):
            raise ValueError('five-element physical role/target/owner mismatch')
        text = Bits(tf['body']); end = tf['handleStart']
        if end != target['bitsize'] or end < 17 or text.bits[end-1] != '1':
            raise ValueError('five-element LTYPE string boundary')
        text.pos = end-17; string_bits = text.little(2)
        if not 0 < string_bits < 0x8000 or end-17 < string_bits:
            raise ValueError('five-element LTYPE string length')
        text.pos = end-17-string_bits; count = text.compact(2)
        if count > 1024 or text.pos + count*16 > end-17:
            raise ValueError('five-element LTYPE name length')
        name = ''.join(chr(text.little(2)) for _ in range(count)).rstrip('\0')
        if name != 'CONTINUOUS' or name != target.get('name'):
            raise ValueError('five-element physical LTYPE name')
        bits = Bits(cf['body']); bits.pos = cf['afterSelf']
        if (bits.compact(2) != 0 or bits.compact(4) != 0
                or bits.take(1) != 1 or bits.take(1) != 0
                or bits.compact(4) != 1 or bits.pos + 1 != cf['handleStart']
                or bits.take(1) != 0):
            raise ValueError('five-element LTYPE_CONTROL physical header/count')
        return frames, line_h, style_h, target_h, control_h
    frames, lh, sh, th, ch = check(data)
    mutations = [(frames[0],x) for x in lh] + [(frames[1],x) for x in sh]
    mutations += [(frames[2],x) for x in th] + [(frames[3],x) for x in ch[1:]]
    for selected, token in mutations:
        for bit in (token['start']+3,token['end']-1):
            bad = bytearray(data); absolute = selected['bodyStart']*8+bit
            bad[absolute//8] ^= 1 << (7-absolute%8)
            bad[selected['crcOffset']:selected['crcOffset']+2] = crc16(
                bad[selected['offset']:selected['crcOffset']]).to_bytes(2,'little')
            try: check(bad)
            except ValueError: pass
            else: raise ValueError('five-element resealed role/target mutation accepted')
            check(data)
    root_bad = bytearray(data); root_bit = frames[3]['bodyStart']*8+ch[0]['start']+3
    root_bad[root_bit//8] ^= 1 << (7-root_bit%8)
    root_bad[frames[3]['crcOffset']:frames[3]['crcOffset']+2] = crc16(
        root_bad[frames[3]['offset']:frames[3]['crcOffset']]).to_bytes(2,'little')
    try: check(root_bad)
    except ValueError: pass
    else: raise ValueError('five-element wrong root role accepted')
    check(data)
    for selected in frames:
        bad = bytearray(data); bad[selected['crcOffset']] ^= 1
        try: check(bad)
        except ValueError: pass
        else: raise ValueError('five-element corrupt frame CRC accepted')
        check(data)
    print('AC1032 five-element: independent frame CRC and handle roles, shared target, control membership and owner verified; libdxfrw decompression')


def author_max(source, destination):
    author_five(source,destination)
    lines=destination.read_text(encoding='utf-8').splitlines()
    pairs=[(int(lines[i]),lines[i+1]) for i in range(0,len(lines),2)]
    start=pairs.index((0,'MLINE'))
    end=next(i for i in range(start+1,len(pairs)) if pairs[i][0]==0)
    entity=[(code,'255' if code==73 else value) for code,value in pairs[start:end]]
    fills=[i for i,(code,_) in enumerate(entity) if code==75]
    if len(fills)!=15: raise ValueError('unexpected five-element MLINE source')
    for index in reversed([fills[4],fills[9],fills[14]]):
        entity[index+1:index+1]=[(74,'2'),(41,'0'),(41,'0'),(75,'0')]*250
    pairs[start:end]=entity
    start=pairs.index((0,'MLINESTYLE'))
    end=next(i for i in range(start+1,len(pairs)) if pairs[i][0]==0)
    style=[(code,'255' if code==71 else value) for code,value in pairs[start:end]]
    for i in range(250):style.extend([(49,str(3.0+0.5*i)),(62,'256'),(6,'BYLAYER')])
    pairs[start:end]=style
    destination.write_text(''.join(f'{code:3d}\n{value}\n' for code,value in pairs),encoding='utf-8')


def author_named(source, destination):
    # The authored names are chosen to make every CMC carry independently
    # identifiable color and book strings, expanding the producer frame.
    author_max(source,destination)
    lines=destination.read_text(encoding='utf-8').splitlines()
    pairs=[(int(lines[i]),lines[i+1]) for i in range(0,len(lines),2)]
    start=pairs.index((0,'MLINESTYLE'))
    end=next(i for i in range(start+1,len(pairs)) if pairs[i][0]==0)
    style=[]
    for code,value in pairs[start:end]:
        style.append((code,value))
        if code==62:
            style.extend([(420,'1193046'),(430,'MyColorBook$DeepBlue')])
    if sum(code==430 for code,_ in style)!=256:
        raise ValueError('expected fill plus 255 named colors')
    pairs[start:end]=style
    destination.write_text(''.join(f'{code:3d}\n{value}\n' for code,value in pairs),encoding='utf-8')


def verify_named_readback(path):
    # ODA's DWG->DXF readback is the text oracle: LibreDWG 0.14 truncates
    # the selected names to one character in its JSON output.
    lines=path.read_text(encoding='utf-8').splitlines()
    if len(lines)%2: raise ValueError('odd readback group/value count')
    pairs=[(int(lines[i]),lines[i+1].strip()) for i in range(0,len(lines),2)]
    start=pairs.index((0,'MLINESTYLE'))
    end=next(i for i in range(start+1,len(pairs)) if pairs[i][0]==0)
    fields=pairs[start:end]
    names=[value for code,value in fields if code==430]
    rgbs=[int(value) for code,value in fields if code==420]
    if names!=['MyColorBook$DeepBlue']*256 or rgbs!=[1193046]*256:
        raise ValueError('ODA readback named color mismatch')


def verify_named_frame(observed,objects):
    data=json.loads(observed.read_text(encoding='utf-8'))
    rows=[row for row in data['OBJECTS'] if row.get('object')=='MLINESTYLE'
          and row.get('handle',[])[-1:]==[0x41]]
    if len(rows)!=1: raise ValueError('missing selected named style')
    style=rows[0]
    if len(style['lines'])!=255 or style.get('ownerhandle',[])[-1:]!=[0x44]:
        raise ValueError('named style count/owner mismatch')
    for element in style['lines']:
        color=element.get('color',{})
        if color.get('rgb')!='c2123456' or color.get('flag')!=3:
            raise ValueError('peer named style RGB/flags mismatch')
    selected=frame(objects.read_bytes(),style,73)
    size=len(selected['body'])
    if not 4096<size<=16384:
        raise ValueError(f'named style body size outside selected boundary: {size}')
    print(f'AC1024 named style: independent CRC and {size}-byte body verified; '
          'decompression uses libdxfrw, name oracle is ODA readback')


def verify_five(observed, objects, count=5):
    # LibreDWG 0.14 reports an over-conservative final-vertex bound for this
    # input, so its final MLINE JSON may omit arrays/style. Use its object
    # inventory/style/dictionary and a separate bit walk of the selected frame.
    data=json.loads(observed.read_text(encoding='utf-8'))
    if data['FILEHEADER']['version']!='AC1024': raise ValueError('wrong five-line version')
    rows=data['OBJECTS']
    def one(predicate):
        found=[x for x in rows if predicate(x)]
        if len(found)!=1: raise ValueError('missing/duplicate selected object')
        return found[0]
    def object_with_handle(handle):
        return one(lambda x:isinstance(x.get('handle'),list) and x['handle'][-1]==handle)
    line,style,dictionary,model=(object_with_handle(x) for x in (0x42,0x41,0x44,1))
    if line.get('entity')!='MLINE' or style.get('object')!='MLINESTYLE' or style.get('name')!='Standard':
        raise ValueError('five-line objects mismatch')
    offsets=sorted([2.5,2.0,1.5,0.5,-0.5]+[3.0+0.5*i for i in range(count-5)],reverse=True)
    if [x['offset'] for x in style['lines']]!=offsets:
        raise ValueError('style offsets mismatch')
    if any(x.get('lt_index')!=0 for x in style['lines']):
        raise ValueError('style linetype index mismatch')
    if dictionary.get('items',{}).get('Standard',[None])[-1]!=0x41 or style.get('ownerhandle',[None])[-1]!=0x44:
        raise ValueError('five-line style ownership mismatch')
    members=model.get('entities',[])
    if model.get('object')!='BLOCK_HEADER' or model.get('name')!='*Model_Space' or sum(x[-1]==0x42 for x in members)!=1 or sum(x[-1]==0x43 for x in members)!=1:
        raise ValueError('five-line modelspace membership mismatch')
    source=objects.read_bytes(); selected=frame(source,line,47); bits=Bits(selected['body'])
    # Position 97 is the selected R2010 line-count position observed
    # independently in the LibreDWG trace, not a general common-header parser.
    bits.pos=97
    if bits.take(8)!=count or bits.compact(2)!=3: raise ValueError('five-line/vertex count mismatch')
    def bd():
        tag=bits.take(2)
        if tag==1:return 1.0
        if tag==2:return 0.0
        if tag==0:return struct.unpack('<d',bytes(bits.take(8) for _ in range(8)))[0]
        raise ValueError('invalid BD')
    def vec():return [bd(),bd(),bd()]
    def close(actual,expected):
        return len(actual)==len(expected) and all(math.isclose(a,b,rel_tol=1e-10,abs_tol=1e-10) for a,b in zip(actual,expected))
    t=1/math.sqrt(29);dx,dz=5*t,2*t
    expected=[((0,0,0),(dx,0,dz),(dz,0,-dx),-1),
              ((10,0,4),(dx,0,-dz),(0,0,-1),-math.sqrt(29)/5),
              ((15,0,2),(dx,0,-dz),(-dz,0,-dx),-1)]
    for point,direction,miter,lower in expected:
        if not close(vec(),point) or not close(vec(),direction) or not close(vec(),miter):
            raise ValueError('five-line vertex geometry mismatch')
        for index in range(count):
            parameter_count=bits.compact(2); params=[bd() for _ in range(parameter_count)]
            fill_count=bits.compact(2); fill=[bd() for _ in range(fill_count)]
            if not close(params,(lower if index==1 else 0,0)) or fill:
                raise ValueError('five-line parameter block mismatch')
    if bits.pos+1!=selected['handleStart'] or bits.take(1)!=0: raise ValueError('string presence boundary mismatch')
    layer,style_ref=bits.handle(),bits.handle()
    if (layer['role'],layer['width'],layer['value'])!=(5,1,0x21) or (style_ref['role'],style_ref['width'],style_ref['value'])!=(5,1,0x41):
        raise ValueError('five-line physical handle role/target mismatch')
    if set(bits.bits[bits.pos:])-{'0'}: raise ValueError('nonzero handle padding')
    print(f'AC1024 {count}-line: independent frame CRC, all vertex blocks and role-5 handles verified; decompression uses libdxfrw')


def checked(command):
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=180, check=False)
    if result.returncode:
        raise RuntimeError(f'command failed ({result.returncode}): {command}\n{result.stdout}')
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--oda', required=True)
    parser.add_argument('--dwgread', required=True)
    parser.add_argument('--probe', required=True)
    parser.add_argument('--objects-probe', required=True)
    parser.add_argument('--workdir', type=Path, required=True)
    args = parser.parse_args()
    args.workdir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='tilted-mline-', dir=args.workdir) as temporary:
        root = Path(temporary)
        source = root / 'input'
        source.mkdir()
        dxf = source / 'tilted.dxf'
        author(args.source, dxf)
        for version, target in (('AC1018','ACAD2004'), ('AC1021','ACAD2007'), ('AC1024','ACAD2010'), ('AC1027','ACAD2013'), ('AC1032','ACAD2018')):
            output = root / version
            output.mkdir()
            checked([args.oda, str(source), str(output), target, 'DWG', '0', '1', '*.dxf'])
            dwg, observed = output / 'tilted.dwg', output / 'tilted.json'
            checked([args.dwgread, '-O', 'JSON', '-o', str(observed), str(dwg)])
            verify(observed, version)
            probe=[args.probe,str(dwg),version]
            objects=output/'objects.bin'
            if version in ('AC1027','AC1032'): probe.extend(['--objects',str(objects)])
            print(checked(probe).strip())
            if version in ('AC1027','AC1032'): verify_ac1027_frames(observed,objects,version)
            for name, artifact in (('source-dxf', dxf), ('oda-dwg', dwg), ('libredwg-json', observed)):
                print(f'{version} {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')
        distinct_source=root/'distinct-source';distinct_source.mkdir()
        distinct_dxf=distinct_source/'distinct.dxf';author_distinct(args.source,distinct_dxf)
        distinct_output=root/'distinct-output';distinct_output.mkdir()
        checked([args.oda,str(distinct_source),str(distinct_output),'ACAD2018','DWG','0','1','*.dxf'])
        distinct_dwg=distinct_output/'distinct.dwg';distinct_json=distinct_output/'distinct.json';distinct_objects=distinct_output/'objects.bin'
        checked([args.dwgread,'-O','JSON','-o',str(distinct_json),str(distinct_dwg)])
        verify(distinct_json,'AC1032',distinct=True)
        print(checked([args.probe,str(distinct_dwg),'AC1032','distinct','--objects',str(distinct_objects)]).strip())
        verify_distinct_frames(distinct_json,distinct_objects)
        for name,artifact in (('source-dxf',distinct_dxf),('oda-dwg',distinct_dwg),('libredwg-json',distinct_json),('objects',distinct_objects)):
            print(f'AC1032 distinct-LTYPE {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')
        five_source=root/'five-source';five_source.mkdir()
        five_dxf=five_source/'five.dxf';author_five(args.source,five_dxf)
        five_output=root/'five-output';five_output.mkdir()
        checked([args.oda,str(five_source),str(five_output),'ACAD2010','DWG','0','1','*.dxf'])
        five_dwg=five_output/'five.dwg';five_json=five_output/'five.json';five_objects=five_output/'objects.bin'
        checked([args.dwgread,'-O','JSON','-o',str(five_json),str(five_dwg)])
        checked([args.objects_probe,str(five_dwg),str(five_objects)])
        verify_five(five_json,five_objects)
        print(checked([args.probe,str(five_dwg),'AC1024','five']).strip())
        for name,artifact in (('source-dxf',five_dxf),('oda-dwg',five_dwg),('libredwg-json',five_json),('objects',five_objects)):
            print(f'AC1024 five-line {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')
        five32_output=root/'five32-output';five32_output.mkdir()
        checked([args.oda,str(five_source),str(five32_output),'ACAD2018','DWG','0','1','*.dxf'])
        five32_dwg=five32_output/'five.dwg';five32_json=five32_output/'five.json';five32_objects=five32_output/'objects.bin'
        checked([args.dwgread,'-O','JSON','-o',str(five32_json),str(five32_dwg)])
        print(checked([args.probe,str(five32_dwg),'AC1032','five','--objects',str(five32_objects)]).strip())
        verify_five_ac1032(five32_json,five32_objects)
        for name,artifact in (('source-dxf',five_dxf),('oda-dwg',five32_dwg),('libredwg-json',five32_json),('objects',five32_objects)):
            print(f'AC1032 five-line {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')
        max_source=root/'max-source';max_source.mkdir()
        max_dxf=max_source/'max.dxf';author_max(args.source,max_dxf)
        max_output=root/'max-output';max_output.mkdir()
        checked([args.oda,str(max_source),str(max_output),'ACAD2010','DWG','0','1','*.dxf'])
        max_dwg=max_output/'max.dwg';max_json=max_output/'max.json';max_objects=max_output/'objects.bin'
        checked([args.dwgread,'-O','JSON','-o',str(max_json),str(max_dwg)])
        checked([args.objects_probe,str(max_dwg),str(max_objects)])
        verify_five(max_json,max_objects,255)
        print(checked([args.probe,str(max_dwg),'AC1024','max']).strip())
        for name,artifact in (('source-dxf',max_dxf),('oda-dwg',max_dwg),('libredwg-json',max_json),('objects',max_objects)):
            print(f'AC1024 255-line {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')
        named_source=root/'named-source';named_source.mkdir()
        named_dxf=named_source/'named.dxf';author_named(args.source,named_dxf)
        named_output=root/'named-output';named_output.mkdir()
        checked([args.oda,str(named_source),str(named_output),'ACAD2010','DWG','0','1','*.dxf'])
        named_dwg=named_output/'named.dwg';named_json=named_output/'named.json';named_objects=named_output/'objects.bin'
        checked([args.dwgread,'-O','JSON','-o',str(named_json),str(named_dwg)])
        checked([args.objects_probe,str(named_dwg),str(named_objects)])
        verify_five(named_json,named_objects,255)
        verify_named_frame(named_json,named_objects)
        readback=root/'named-readback';readback.mkdir()
        checked([args.oda,str(named_output),str(readback),'ACAD2010','DXF','0','1','named.dwg'])
        verify_named_readback(readback/'named.dxf')
        print(checked([args.probe,str(named_dwg),'AC1024','named']).strip())
        for name,artifact in (('source-dxf',named_dxf),('oda-dwg',named_dwg),('libredwg-json',named_json),('objects',named_objects),('oda-readback-dxf',readback/'named.dxf')):
            print(f'AC1024 named-color {name} sha256={hashlib.sha256(artifact.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
