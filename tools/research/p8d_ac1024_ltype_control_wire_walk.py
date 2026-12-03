#!/usr/bin/env python3
"""Independent fixed-profile control frame walk; no semantic-name claim."""
import json
import sys

CONTROL = bytes.fromhex('0e00460e00416880900c08444c440c43c00d9c')
NEXT = bytes.fromhex('1d00180e4043eb482008421002c8021002600278021802580000051801410550d5c3')

def crc(data):
    value = 0xc0c1
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xa001 if value & 1 else 0)
    return value

def check_crc(frame):
    return len(frame) >= 2 and crc(frame[:-2]) == int.from_bytes(frame[-2:], 'little')

class Cursor:
    def __init__(self, body):
        self.bits = ''.join(f'{b:08b}' for b in body)
        self.pos = 0
    def take(self, n):
        part = self.bits[self.pos:self.pos+n]
        if len(part) != n:
            raise ValueError('truncated')
        self.pos += n
        return int(part, 2)
    def short(self):
        tag = self.take(2)
        return (self.take(16) if tag == 0 else self.take(8) if tag == 1
                else 0 if tag == 2 else 256)
    def long(self):
        tag = self.take(2)
        if tag == 3:
            raise ValueError('invalid BL')
        return self.take(32) if tag == 0 else self.take(8) if tag == 1 else 0
    def handle(self):
        role, size = self.take(4), self.take(4)
        return [role, size, self.take(size * 8) if size else 0]

def walk(control, following):
    if (len(control) != 19 or control[:3] != b'\x0e\x00\x46' or not check_crc(control)
            or len(following) != 34 or following[:3] != b'\x1d\x00\x18' or not check_crc(following)):
        raise ValueError('frame or CRC')
    c = Cursor(control[3:-2])
    assert c.take(2) == 0 and c.take(8) == 0x38 and c.handle() == [0, 1, 5]
    assert c.pos == 26 and c.short() == 0 and c.pos == 28
    assert c.long() == 0 and c.pos == 30 and c.take(1) == 0
    assert c.long() == 1 and c.pos == 41 and c.take(1) == 0 and c.pos == 42
    slots = [c.handle() for _ in range(5)]
    assert slots == [[4,0,0], [3,0,0], [2,1,17], [3,1,16], [3,1,15]]
    assert c.take(6) == 0 and c.pos == 112
    n = Cursor(following[3:-2])
    assert n.take(2) == 0 and n.take(8) == 0x39 and n.handle() == [0,1,15]
    return {'data_end':42, 'handle_and_padding_bits':70, 'slots':slots,
            'following_type':57, 'following_handle':15,
            'control_crc':f'{crc(control[:-2]):04x}',
            'following_crc':f'{crc(following[:-2]):04x}',
            'semantic_slot_names_proven':False}

def selftest():
    observed = walk(CONTROL, NEXT)
    for bit in (0,10,22,26,28,30,31,40,41,42,46,50,54,58,62,66,74,78,82,90,94,98,106,111):
        candidate = bytearray(CONTROL)
        candidate[3 + bit//8] ^= 0x80 >> (bit%8)
        candidate[-2:] = crc(candidate[:-2]).to_bytes(2, 'little')
        try:
            walk(candidate, NEXT)
        except (AssertionError, ValueError):
            continue
        raise AssertionError(f'control mutation accepted: {bit}')
    for bit in (0,9,10,22):
        candidate = bytearray(NEXT)
        candidate[3 + bit//8] ^= 0x80 >> (bit%8)
        candidate[-2:] = crc(candidate[:-2]).to_bytes(2, 'little')
        try:
            walk(CONTROL, candidate)
        except (AssertionError, ValueError):
            continue
        raise AssertionError(f'following mutation accepted: {bit}')
    print(json.dumps(observed, sort_keys=True))

if __name__ == '__main__':
    if sys.argv[1:] != ['--self-test']:
        sys.exit('usage: p8d_ac1024_ltype_control_wire_walk.py --self-test')
    selftest()
