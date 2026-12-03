#!/usr/bin/env python3
"""Create checksum-resealed scratch controls from one local ODA AC1024 source.

Pinned verifier decompression traces literal origins and refuses when any changed
byte is shared with another decoded byte. The output is a control, not a repair
or a producer witness. No drawing payload is stored in the repository.
"""
import argparse
from collections import Counter
import importlib.util
import json
from pathlib import Path
import struct

SOURCE_SHA = 'c41d84eb4c7f5cd6e9dbcf5b85c4ad75666677fedc406b2543963aeca93ace06'
OBJECTS_SHA = '92b4fde2a9f14c50371ba1b06d46de3724ff60849c02f3c4fdcb54c3e8a7317f'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('decoded_objects', type=Path)
    parser.add_argument('--verifier', required=True, type=Path)
    parser.add_argument('--output-dir', required=True, type=Path)
    parser.add_argument('--native-line', action='store_true',
                        help='also emit selected producer LINE frame controls')
    parser.add_argument('--native-block', action='store_true',
                        help='also emit selected producer BLOCK control/member controls')
    args = parser.parse_args()
    helper = Path(__file__).with_name('mutate_ac1024_header_suffix_traced.py')
    spec = importlib.util.spec_from_file_location('ac1024_traced', helper)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    r2004, structural = module.load_verifier(args.verifier)
    probe = module.load_header_probe()
    raw = args.source.read_bytes()
    objects = args.decoded_objects.read_bytes()
    if module.sha(raw) != SOURCE_SHA or module.sha(objects) != OBJECTS_SHA:
        raise ValueError('unexpected source or decoded OBJECTS hash')
    checked = structural.check_bytes(raw)
    if checked.findings or checked.unsupported:
        raise ValueError('source container check failed')
    layout = structural.read_layout(raw)
    sections = [s for s in layout.sections if s.name == 'AcDb:AcDbObjects']
    if len(sections) != 1 or sections[0].compressed != 2:
        raise ValueError('unexpected OBJECTS section')
    section = sections[0]
    pages = [p for p in section.pages if p.start_offset == 0]
    if len(pages) != 1:
        raise ValueError('unexpected first OBJECTS page')
    ref = pages[0]
    physical = [p for p in layout.pages if p.number == ref.number]
    if len(physical) != 1 or section.max_page_size > 1024 * 1024:
        raise ValueError('unexpected OBJECTS page map')
    page = physical[0].address
    payload = page + 32
    decoded, origins = module.traced_decoder(r2004)(
        raw[payload:payload + ref.data_size], section.max_page_size)
    if decoded != objects[:len(decoded)]:
        raise ValueError('independent decompression does not match OBJECTS')
    counts = Counter(origins)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    controls = [('role', 49, 13, 50), ('target', 49, 13, 58), ('name', 895, 33, 100)]
    if args.native_line:
        controls += [('line-xdict', 2857, 44, 33), ('line-ltype', 2857, 44, 38),
                     ('line-footer', 2857, 44, 328), ('line-layer-role', 2857, 44, 329),
                     ('line-layer-target', 2857, 44, 337)]
    if args.native_block:
        # BLOCK_RECORD owner bytes are shared compressed literals in this
        # source; they are deliberately not altered by this physical mutator.
        controls += [('block-control-role', 4, 10, 42),
                     ('block-control-target', 4, 10, 50),
                     ('block-member-role', 660, 49, 338),
                     ('block-member-target', 660, 49, 346)]
    for name, frame, body, bit in controls:
        crc_at = frame + 3 + body
        if probe.crc16(decoded[frame:crc_at]) != struct.unpack_from('<H', decoded, crc_at)[0]:
            raise ValueError('source frame CRC mismatch')
        changed = bytearray(decoded)
        changed[frame + 3 + bit // 8] ^= 0x80 >> (bit % 8)
        struct.pack_into('<H', changed, crc_at, probe.crc16(changed[frame:crc_at]))
        indexes = [i for i, (a, b) in enumerate(zip(decoded, changed)) if a != b]
        if not indexes or any(counts[origins[i]] != 1 for i in indexes):
            raise ValueError('mutation would affect a shared compressed literal')
        result = bytearray(raw)
        for i in indexes:
            result[payload + origins[i]] ^= decoded[i] ^ changed[i]
        mask = 0x4164536B ^ page
        header = bytearray().join(struct.pack('<I', struct.unpack_from('<I', result, page + i)[0] ^ mask)
                                  for i in range(0, 32, 4))
        if struct.unpack_from('<I', header)[0] != 0x4163043B:
            raise ValueError('unexpected page header')
        struct.pack_into('<I', header, 28, probe.checksum(result[payload:payload + ref.data_size]))
        struct.pack_into('<I', header, 24, 0)
        struct.pack_into('<I', header, 24, probe.checksum(header, struct.unpack_from('<I', header, 28)[0]))
        for i in range(0, 32, 4):
            struct.pack_into('<I', result, page + i, struct.unpack_from('<I', header, i)[0] ^ mask)
        if r2004.decompress(result[payload:payload + ref.data_size], section.max_page_size) != changed:
            raise ValueError('mutation changed other decoded data')
        checked = structural.check_bytes(result)
        if checked.findings or checked.unsupported:
            raise ValueError('mutated container check failed')
        destination = args.output_dir / (name + '.dwg')
        with destination.open('xb') as out:
            out.write(result)
        print(json.dumps({'variant': name, 'sha256': module.sha(result),
                          'changedDecodedOffsets': indexes,
                          'literalOrigins': [origins[i] for i in indexes]}))


if __name__ == '__main__':
    main()
