#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check one ODA AC1024 large-linetype LINE/LAYER source profile."""
from pathlib import Path
import json


def find(pairs, needle, start=0):
    matches = [i for i in range(start, len(pairs) - len(needle) + 1)
               if pairs[i:i + len(needle)] == needle]
    if len(matches) != 1:
        raise ValueError(f'expected unique {needle}, got {len(matches)}')
    return matches[0]


def generate(source, output, count):
    raw = source.read_text(encoding='utf-8').splitlines()
    if len(raw) % 2:
        raise ValueError('incomplete DXF group/value pairs')
    pairs = [(int(raw[i]), raw[i + 1]) for i in range(0, len(raw), 2)]
    seed = find(pairs, [(9, '$HANDSEED')])
    if pairs[seed + 1][0] != 5:
        raise ValueError('missing handle seed')
    pairs[seed + 1] = (5, '500')
    table = find(pairs, [(0, 'TABLE'), (2, 'LTYPE')])
    if pairs[table + 2] != (70, '1'):
        raise ValueError('unexpected source LTYPE count')
    pairs[table + 2] = (70, str(count))
    end = next(i for i in range(table + 2, len(pairs)) if pairs[i] == (0, 'ENDTAB'))
    records = []
    for i in range(count - 1):
        records.extend([(0, 'LTYPE'), (5, f'{0x100 + i:X}'),
                        (100, 'AcDbSymbolTableRecord'), (100, 'AcDbLinetypeTableRecord'),
                        (2, f'LCNT_{i:03d}'), (70, '0'), (3, f'Test {i:03d}'),
                        (72, '65'), (73, '2'), (40, '1.0'), (49, '0.5'), (74, '0'),
                        (49, '-0.5'), (74, '0')])
    pairs[end:end] = records
    table = find(pairs, [(0, 'TABLE'), (2, 'LAYER')])
    if pairs[table + 2] != (70, '1'):
        raise ValueError('unexpected source LAYER count')
    pairs[table + 2] = (70, '2')
    end = next(i for i in range(table + 2, len(pairs)) if pairs[i] == (0, 'ENDTAB'))
    pairs[end:end] = [(0, 'LAYER'), (5, '400'), (100, 'AcDbSymbolTableRecord'),
                      (100, 'AcDbLayerTableRecord'), (2, 'COUNT_LAYER'), (70, '0'),
                      (62, '7'), (6, f'LCNT_{count - 2:03d}')]
    entities = find(pairs, [(0, 'SECTION'), (2, 'ENTITIES')])
    end = next(i for i in range(entities + 2, len(pairs)) if pairs[i] == (0, 'ENDSEC'))
    pairs[entities + 2:end] = [(0, 'LINE'), (5, '401'), (330, '1'), (100, 'AcDbEntity'),
                               (8, 'COUNT_LAYER'), (6, f'LCNT_{count - 2:03d}'),
                               (100, 'AcDbLine'), (10, '0.0'), (20, '0.0'), (30, '0.0'),
                               (11, '4.0'), (21, '0.0'), (31, '0.0')]
    with (output / f'count_{count}.dxf').open('w', encoding='utf-8', newline='\n') as out:
        out.write(''.join(f'{code:3d}\n{value}\n' for code, value in pairs))


# Independent frame/CRC walk over libdxfrw-decompressed OBJECTS bytes.
# Offset space is the decompressed section; decompression is not independent.
def crc16(data):
    value = 0xc0c1
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xa001 if value & 1 else 0)
    return value


class Bits:
    def __init__(self, data):
        self.bits = ''.join(f'{byte:08b}' for byte in data)
        self.pos = 0

    def take(self, count):
        begin = self.pos
        self.pos += count
        if self.pos > len(self.bits):
            raise ValueError('truncated bits')
        return int(self.bits[begin:self.pos], 2) if count else 0

    def little(self, count):
        return sum(self.take(8) << (8 * i) for i in range(count))

    def compact(self, width):
        tag = self.take(2)
        if tag == 0:
            return self.little(width)
        if tag == 1:
            return self.take(8)
        if tag == 2:
            return 0
        if width == 2:
            return 256
        raise ValueError('invalid BL tag')

    def handle(self):
        start = self.pos
        role, width = self.take(4), self.take(4)
        return {'role': role, 'width': width, 'value': self.take(width * 8),
                'start': start, 'end': self.pos}


def frame(data, entry, object_type):
    size, handle = entry['size'], entry['handle'][-1]
    if not 0 < size < 32768:
        raise ValueError('unsupported modular-short frame size')
    matches = []
    for offset in range(len(data) - 5):
        if data[offset] != (size & 255) or data[offset + 1] != (size >> 8):
            continue
        position, bits, shift = offset + 2, 0, 0
        while position < len(data):
            byte = data[position]
            position += 1
            bits |= (byte & 127) << shift
            shift += 7
            if not byte & 128:
                break
            if shift > 28:
                break
        else:
            continue
        if shift > 28 or bits > size * 8 or position + size + 2 > len(data):
            continue
        body = data[position:position + size]
        cursor = Bits(body)
        if cursor.take(10) != object_type:
            continue
        own = cursor.handle()
        if own['role'] != 0 or own['value'] != handle:
            continue
        stored = int.from_bytes(data[position + size:position + size + 2], 'little')
        calculated = crc16(data[offset:position + size])
        if stored == calculated:
            matches.append({'body': body, 'offset': offset, 'bodyStart': position,
                            'crcOffset': position + size, 'crc16': calculated,
                            'handleStart': size * 8 - bits, 'afterSelf': cursor.pos})
    if len(matches) != 1:
        raise ValueError(f'expected one CRC-valid type {object_type} handle {handle:x}, got {len(matches)}')
    return matches[0]


def control_walk(data, entry, target, expected):
    found = frame(data, entry, 56)
    bits = Bits(found['body'])
    bits.pos = found['afterSelf']
    if bits.compact(2) != 0 or bits.compact(4) != 0:
        raise ValueError('unexpected EED/reactors')
    xdict_missing = bits.take(1)
    count_start = bits.pos
    count = bits.compact(4)
    count_end = bits.pos
    boundary = found['handleStart']
    if (count != expected or count != len(entry['entries']) or boundary != entry['bitsize']
            or boundary - bits.pos != 1 or bits.take(1) != 0):
        raise ValueError('count or physical string/handle boundary mismatch')
    if (count_start, count_end) != (39, 49 if count == 255 else 73):
        raise ValueError('unexpected selected BL span')
    owner = bits.handle()
    if (owner['role'], owner['width'], owner['value']) != (4, 0, 0):
        raise ValueError('control owner is not role-4 null')
    if not xdict_missing:
        xdict = bits.handle()
        if (xdict['role'], xdict['width'], xdict['value']) != (3, 0, 0):
            raise ValueError('control extension dictionary')
    ordinary = [bits.handle() for _ in range(count)]
    if (any(item['role'] != 2 or item['width'] == 0 or item['value'] == 0 for item in ordinary)
            or [item['value'] for item in ordinary] != [ref[-1] for ref in entry['entries']]
            or len({item['value'] for item in ordinary}) != count):
        raise ValueError('ordinary handle role/order/uniqueness mismatch')
    selected = ordinary[-1]
    if (selected['role'], selected['width'], selected['value']) != (2, 2, target):
        raise ValueError('selected ordinary target/width/role mismatch')
    special = [bits.handle(), bits.handle()]
    if (any(item['role'] != 3 or item['width'] == 0 for item in special)
            or [item['value'] for item in special] != [entry['byblock'][-1], entry['bylayer'][-1]]):
        raise ValueError('special handle role/order mismatch')
    padding = len(bits.bits) - bits.pos
    if not 0 <= padding < 8 or bits.take(padding) != 0:
        raise ValueError('invalid handle padding')
    return found, selected, special


def ltype_walk(data, entry, expected_name, control):
    found = frame(data, entry, 57)
    boundary = found['handleStart']
    bits = Bits(found['body'])
    if boundary < 17 or boundary != entry['bitsize'] or bits.bits[boundary - 1] != '1':
        raise ValueError('LTYPE string-stream boundary')
    bits.pos = boundary - 17
    string_bits = bits.little(2)
    if not 0 < string_bits < 0x8000 or boundary - 17 < string_bits:
        raise ValueError('LTYPE string-stream length')
    bits.pos = boundary - 17 - string_bits
    units = bits.compact(2)
    if units > 1024 or bits.pos + units * 16 > boundary - 17:
        raise ValueError('LTYPE name exceeds its string stream')
    name = ''.join(chr(bits.little(2)) for _ in range(units)).rstrip('\0')
    if name != expected_name or name != entry['name']:
        raise ValueError('physical LTYPE name mismatch')
    bits.pos = boundary
    owner = bits.handle()
    if (owner['role'], owner['width'], owner['value']) != (4, 2, control):
        raise ValueError('physical LTYPE owner mismatch')
    return found, owner


def resealed_bit_flip(data, found, bit_position):
    changed = bytearray(data)
    absolute = found['bodyStart'] * 8 + bit_position
    changed[absolute // 8] ^= 0x80 >> (absolute % 8)
    checksum = crc16(changed[found['offset']:found['crcOffset']])
    changed[found['crcOffset']:found['crcOffset'] + 2] = checksum.to_bytes(2, 'little')
    return bytes(changed)


def refuse_then_retry(test, changed):
    try:
        test(changed)
    except (ValueError, AssertionError):
        pass
    else:
        raise ValueError('CRC-resealed corruption was accepted')


def graph(count, path):
    drawing = json.loads(path.read_text(encoding='utf-8'))
    if drawing['FILEHEADER']['version'] != 'AC1024':
        raise ValueError('wrong DWG version')
    rows = drawing['OBJECTS']

    def one(predicate):
        matches = [row for row in rows if predicate(row)]
        if len(matches) != 1:
            raise ValueError(f'expected one object, found {len(matches)}')
        return matches[0]

    def lookup(handle):
        return one(lambda row: isinstance(row.get('handle'), list) and row['handle'][-1] == handle)

    def token(reference, role, value):
        return isinstance(reference, list) and len(reference) >= 3 and reference[0] == role and reference[-1] == value

    control = one(lambda row: row.get('object') == 'LTYPE_CONTROL')
    control_id = control['handle'][-1]
    entries = control['entries']
    if control_id != 0x500 or len(entries) != count or len({ref[-1] for ref in entries}) != count:
        raise ValueError('control identity/count/uniqueness')
    for reference in entries:
        target = lookup(reference[-1])
        if (not token(reference, 2, reference[-1]) or target.get('object') != 'LTYPE'
                or not token(target.get('ownerhandle'), 4, control_id)):
            raise ValueError('ordinary target/owner mismatch')
    for key in ('byblock', 'bylayer'):
        reference = control[key]
        target = lookup(reference[-1])
        if (not token(reference, 3, reference[-1]) or target.get('object') != 'LTYPE'
                or not token(target.get('ownerhandle'), 4, control_id)):
            raise ValueError('special target/owner mismatch')
    line = one(lambda row: row.get('entity') == 'LINE')
    layer, ltype = lookup(line['layer'][-1]), lookup(line['ltype'][-1])
    target = ltype['handle'][-1]
    expected_target = 0x100 + count - 2
    if (line['handle'][-1] != 0x401 or line.get('entmode') != 2 or line.get('ltype_flags') != 3
            or not token(line['layer'], 5, 0x400) or not token(line['ltype'], 5, expected_target)
            or layer.get('object') != 'LAYER' or layer.get('name') != 'COUNT_LAYER'
            or not token(layer.get('ltype'), 5, expected_target) or ltype.get('object') != 'LTYPE'
            or ltype.get('name') != f'LCNT_{count - 2:03d}' or target != expected_target
            or entries[-1][-1] != target or sum(ref[-1] == target for ref in entries) != 1):
        raise ValueError('selected LINE/LAYER/linetype graph mismatch')
    model = one(lambda row: row.get('object') == 'BLOCK_HEADER' and row.get('name') == '*Model_Space')
    if sum(ref[-1] == line['handle'][-1] for ref in model['entities']) != 1:
        raise ValueError('LINE modelspace membership')
    return control, ltype, target


def physical(count, objects, control, ltype, target):
    control_frame, selected, specials = control_walk(objects, control, target, count)
    ltype_frame, owner = ltype_walk(objects, ltype, f'LCNT_{count - 2:03d}', 0x500)
    # Flip a selected role and target bit, separately; preserve the object CRC
    # so refusal tests the raw relationship rather than just a checksum.
    for bit in (selected['start'] + 3, selected['end'] - 1):
        altered = resealed_bit_flip(objects, control_frame, bit)
        frame(altered, control, 56)  # Assert the mutated frame still has a valid CRC.
        refuse_then_retry(lambda data: control_walk(data, control, target, count), altered)
        control_walk(objects, control, target, count)
    altered = resealed_bit_flip(objects, ltype_frame, owner['start'] + 3)
    frame(altered, ltype, 57)
    refuse_then_retry(lambda data: ltype_walk(data, ltype, f'LCNT_{count - 2:03d}', 0x500), altered)
    ltype_walk(objects, ltype, f'LCNT_{count - 2:03d}', 0x500)
    print(f'count={count} physical selected ordinal={count - 1} role=2 target={target:x} '
          f'control-crc={control_frame["crc16"]:04x} ltype-crc={ltype_frame["crc16"]:04x} '
          f'special-role-order={[item["role"] for item in specials]}')


def checked(command):
    import subprocess
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=180, check=False)
    if result.returncode:
        raise RuntimeError(f'command failed ({result.returncode}): {command}\n{result.stdout}')
    return result.stdout


def main():
    import argparse
    import hashlib
    import tempfile

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--oda', required=True)
    parser.add_argument('--dwgread', required=True)
    parser.add_argument('--extract', required=True)
    parser.add_argument('--probe', required=True)
    parser.add_argument('--workdir', required=True, type=Path)
    args = parser.parse_args()
    args.workdir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='large-ltype-', dir=args.workdir) as temporary:
        root = Path(temporary)
        source, output = root / 'source', root / 'output'
        source.mkdir()
        output.mkdir()
        for count in (255, 256, 257):
            generate(args.source, source, count)
        checked([args.oda, str(source), str(output), 'ACAD2010', 'DWG', '0', '1', '*.dxf'])
        for count in (255, 256, 257):
            drawing = output / f'count_{count}.dwg'
            decoded = output / f'count_{count}.json'
            objects = output / f'count_{count}.objects'
            checked([args.dwgread, '-O', 'JSON', '-o', str(decoded), str(drawing)])
            checked([args.extract, str(drawing), str(objects)])
            control, ltype, target = graph(count, decoded)
            physical(count, objects.read_bytes(), control, ltype, target)
            print(checked([args.probe, str(drawing), str(count)]).strip())
            for label, path in (('source-dxf', source / f'count_{count}.dxf'),
                                ('oda-dwg', drawing), ('libredwg-json', decoded),
                                ('objects-section', objects)):
                print(f'{count} {label} sha256={hashlib.sha256(path.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
