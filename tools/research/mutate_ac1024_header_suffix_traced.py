#!/usr/bin/env python3
"""Create a scratch-only HEADER suffix mutation using pinned LZ provenance.

The verifier dependency is a separately downloaded checkout of
realDragonium/dwg-verifier at 5a7dc5c6790cd8fece1494c710585019a253dbba.
This tool is an experiment, not a DWG repair or a support qualification.
"""
import argparse
import hashlib
import importlib.util
import inspect
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

PINNED = {
    '__init__.py': 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
    'r2004.py': '3b0c692a41f0319687f221d6ed0c4bf35919641cf2de29c6e024d8f127ae24b1',
    'structural.py': '8fd01b73158cbabf8944ff3d903ac83af9a1215e2315ee6cbadd31b444b776b1',
    'report.py': '8b0ea26b0d64c73fdca20683aae192c731ed2448b0fe64e751bafba9c04d4a6d',
}
MAX_WINDOW = 1024 * 1024
MAX_SOURCE = 512 * 1024 * 1024


def sha(data):
    return hashlib.sha256(data).hexdigest()


def load_verifier(checkout):
    package = checkout / 'src' / 'dwgcheck'
    for name, expected in PINNED.items():
        if sha((package / name).read_bytes()) != expected:
            raise ValueError('verifier dependency does not match pinned source: ' + name)
    sys.path.insert(0, str(package.parent))
    from dwgcheck import r2004, structural
    if (Path(r2004.__file__).resolve() != (package / 'r2004.py').resolve()
            or Path(structural.__file__).resolve() != (package / 'structural.py').resolve()):
        raise ValueError('loaded verifier does not match the pinned checkout')
    return r2004, structural


def traced_decoder(r2004):
    code = inspect.getsource(r2004.decompress)
    replacements = (
        ('def decompress(', 'def traced('),
        ('    out = bytearray()\n', '    out = bytearray()\n    origins = []\n'),
        ('        out.extend(data[pos : pos + count])\n',
         '        out.extend(data[pos : pos + count])\n        origins.extend(range(pos, pos + count))\n'),
        ('            out.extend(chunk)\n',
         '            out.extend(chunk)\n            origins.extend(origins[start : start + len(chunk)])\n'),
        ('    return bytes(out)\n', '    return bytes(out), origins\n'),
    )
    for old, new in replacements:
        if code.count(old) != 1:
            raise ValueError('pinned decoder shape changed')
        code = code.replace(old, new)
    namespace = dict(r2004.__dict__)
    exec(code, namespace)  # Pinned source was verified before import.
    return namespace['traced']


def logical_header_size(data, layout, structural, r2004):
    page = next(p for p in layout.pages if p.number == layout.header.section_map_id)
    raw = structural._read_system_page(data, page.address, r2004.PAGE_TYPE_SECTION_MAP,
                                       'section map', 'T1.sectionmap')
    count = struct.unpack_from('<I', raw, 0)[0]
    pos, sizes = 0x14, []
    for _ in range(count):
        if pos + 0x60 > len(raw):
            raise ValueError('section map is truncated')
        size, pages = struct.unpack_from('<QI', raw, pos)
        name = raw[pos + 0x20:pos + 0x60].split(b'\0', 1)[0]
        pos += 0x60
        if pages > (len(raw) - pos) // 16:
            raise ValueError('section page list is truncated')
        pos += pages * 16
        if name == b'AcDb:Header':
            sizes.append(size)
    if pos != len(raw) or len(sizes) != 1:
        raise ValueError('HEADER section identity is ambiguous')
    return sizes[0]


def load_header_probe():
    probe_path = Path(__file__).resolve().parents[1] / 'mutate_r2004_header_suffix_probe.py'
    spec = importlib.util.spec_from_file_location('header_probe', probe_path)
    probe = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(probe)
    return probe


def run(args):
    r2004, structural = load_verifier(args.verifier)
    probe = load_header_probe()
    if args.source.stat().st_size > MAX_SOURCE or args.decoded_header.stat().st_size > MAX_WINDOW:
        raise ValueError('source or logical HEADER exceeds the experiment limit')
    drawing = bytearray(args.source.read_bytes())
    logical = args.decoded_header.read_bytes()
    if sha(drawing) != args.source_sha256.lower() or drawing[:6] != b'AC1024':
        raise ValueError('source hash or version does not match')
    result = structural.check_bytes(drawing)
    if result.findings or result.unsupported:
        raise ValueError('source failed the pinned independent container check')
    layout = structural.read_layout(drawing)
    sections = [s for s in layout.sections if s.name == 'AcDb:Header']
    if len(sections) != 1 or len(sections[0].pages) != 1 or sections[0].compressed != 2:
        raise ValueError('HEADER is not a single compressed page')
    section, page_ref = sections[0], sections[0].pages[0]
    if (page_ref.start_offset != 0 or section.max_page_size > MAX_WINDOW
            or logical_header_size(drawing, layout, structural, r2004) != len(logical)):
        raise ValueError('logical HEADER size or page window is invalid')
    pages = [p for p in layout.pages if p.number == page_ref.number]
    if len(pages) != 1:
        raise ValueError('HEADER physical page identity is ambiguous')
    page_at = pages[0].address
    payload_at, compressed = page_at + 32, page_ref.data_size
    if payload_at + compressed > len(drawing):
        raise ValueError('compressed page exceeds source')
    end = logical.find(probe.END)
    if (not logical.startswith(probe.BEGIN) or end < 22
            or logical.find(probe.END, end + 1) != -1):
        raise ValueError('HEADER sentinel mismatch')
    crc_pos = end - 2
    declared = struct.unpack_from('<I', logical, 16)[0]
    if not (20 + declared == crc_pos or
            (logical[20:24] == bytes(4) and 24 + declared == crc_pos)):
        raise ValueError('HEADER envelope size mismatch')
    if probe.crc16(logical[16:crc_pos]) != struct.unpack_from('<H', logical, crc_pos)[0]:
        raise ValueError('HEADER envelope CRC mismatch')
    suffix_at = end + len(probe.END)
    if suffix_at >= len(logical):
        raise ValueError('HEADER has no suffix')
    compressed_data = bytes(drawing[payload_at:payload_at + compressed])
    decoded, origins = traced_decoder(r2004)(compressed_data, section.max_page_size)
    if decoded[:len(logical)] != logical or len(origins) != len(decoded):
        raise ValueError('independent decompression does not match logical HEADER')
    roots = set(origins[suffix_at:len(logical)])
    if any(root in roots and not suffix_at <= index < len(logical)
           for index, root in enumerate(origins)):
        raise ValueError('a suffix literal also contributes outside the suffix')
    for root in roots:
        if not 0 <= root < compressed:
            raise ValueError('literal origin is out of bounds')
        at = payload_at + root
        drawing[at] = 0 if args.variant == 'zero' else drawing[at] ^ 0xA5
    mask = 0x4164536B ^ page_at
    header = bytearray().join(struct.pack('<I', struct.unpack_from('<I', drawing, page_at + i)[0] ^ mask)
                              for i in range(0, 32, 4))
    if struct.unpack_from('<I', header, 0)[0] != 0x4163043B:
        raise ValueError('unexpected page header')
    struct.pack_into('<I', header, 28, probe.checksum(drawing[payload_at:payload_at + compressed]))
    struct.pack_into('<I', header, 24, 0)
    struct.pack_into('<I', header, 24, probe.checksum(header, struct.unpack_from('<I', header, 28)[0]))
    for i in range(0, 32, 4):
        struct.pack_into('<I', drawing, page_at + i, struct.unpack_from('<I', header, i)[0] ^ mask)
    modified = r2004.decompress(drawing[payload_at:payload_at + compressed], section.max_page_size)
    expected = (bytes(len(logical) - suffix_at) if args.variant == 'zero'
                else bytes(x ^ 0xA5 for x in logical[suffix_at:]))
    if (modified[:suffix_at] != decoded[:suffix_at] or modified[suffix_at:len(logical)] != expected
            or modified[len(logical):] != decoded[len(logical):]):
        raise ValueError('mutation changed data outside the suffix')
    result = structural.check_bytes(drawing)
    if result.findings or result.unsupported:
        raise ValueError('mutated file failed the pinned container check')
    with args.output.open('xb') as output:
        output.write(drawing)
    print('suffix_bytes={} literal_roots={} sha256={}'.format(
        len(logical) - suffix_at, len(roots), sha(drawing)))


MECHANICAL_SOURCE_SHA256 = '854c8ebed8726add72ba4a9a2a19ba0d010372f5cadefb40e648cdf881cad858'
MECHANICAL_TARGETS = {'global': 0x98, 'byblock': 0x97, 'wrong-kind': 0x15}
MECHANICAL_HEADER_HANDLES = bytes.fromhex('5110520178511551965202425118')
MECHANICAL_MATERIAL_OFFSET = 779


def require(condition, message):
    if not condition:
        raise ValueError(message)


def mechanical_variants(source, verifier, directory):
    require(source.stat().st_size == 142267, 'unexpected mechanical source size')
    original = source.read_bytes()
    require(sha(original) == MECHANICAL_SOURCE_SHA256, 'mechanical source SHA-256 mismatch')
    r2004, structural = load_verifier(verifier)
    probe = load_header_probe()
    layout = structural.read_layout(original)
    section, = (row for row in layout.sections if row.name == 'AcDb:Header')
    ref, = section.pages
    page, = (row for row in layout.pages if row.number == ref.number)
    require(section.compressed != 1 and ref.start_offset == 0, 'unexpected HEADER layout')
    require(structural._check_data_page(original, section, ref, page, section.name) is None,
            'original HEADER data page failed validation')
    payload_at = page.address + r2004.DATA_PAGE_HEADER_SIZE
    payload = original[payload_at:payload_at + ref.data_size]
    decoded, origins = traced_decoder(r2004)(payload, section.max_page_size)
    require(decoded == r2004.decompress(payload, section.max_page_size),
            'traced and independent decompressions differ')
    logical_size = logical_header_size(original, layout, structural, r2004)
    logical = decoded[:logical_size]
    end = logical.find(probe.END)
    crc_at = end - 2
    require(logical.startswith(probe.BEGIN) and crc_at > MECHANICAL_MATERIAL_OFFSET
            and logical.find(probe.END, end + 1) == -1, 'unexpected HEADER envelope')
    require(probe.crc16(logical[16:crc_at]) == int.from_bytes(logical[crc_at:end], 'little'),
            'original HEADER CRC mismatch')
    start = logical.find(MECHANICAL_HEADER_HANDLES)
    require(start != -1 and logical.find(MECHANICAL_HEADER_HANDLES, start + 1) == -1
            and start + 8 == MECHANICAL_MATERIAL_OFFSET, 'mechanical HEADER material span mismatch')

    paths = {'original': source}
    for name, handle in MECHANICAL_TARGETS.items():
        changed = bytearray(decoded)
        changed[MECHANICAL_MATERIAL_OFFSET] = handle
        struct.pack_into('<H', changed, crc_at, probe.crc16(changed[16:crc_at]))
        patched_payload = bytearray(payload)
        for offset, (before, after) in enumerate(zip(decoded, changed)):
            if before != after:
                patched_payload[origins[offset]] = after
        require(r2004.decompress(patched_payload, section.max_page_size) == changed,
                'a compressed literal affects bytes outside the expected HEADER edit')
        drawing = bytearray(original)
        drawing[payload_at:payload_at + ref.data_size] = patched_payload
        header = bytearray(r2004.unmask_data_page_header(original[page.address:payload_at],
                                                        page.address))
        checksum = r2004.page_checksum(patched_payload)
        struct.pack_into('<II', header, 24, 0, checksum)
        struct.pack_into('<I', header, 24, r2004.page_checksum(header, checksum))
        mask = 0x4164536B ^ page.address
        for offset in range(0, len(header), 4):
            word, = struct.unpack_from('<I', header, offset)
            struct.pack_into('<I', drawing, page.address + offset, word ^ mask)
        result = structural.check_bytes(drawing)
        require(not result.findings and not result.unsupported,
                f'{name}: derivative failed the pinned container check')
        path = directory / f'{name}.dwg'
        with path.open('xb') as out:
            out.write(drawing)
        paths[name] = path
    return paths


def check_mechanical_peer(paths, decoder):
    def read(path):
        completed = subprocess.run([decoder, '-O', 'JSON', path], check=True,
                                   capture_output=True, timeout=30)
        document = json.loads(completed.stdout)
        return document['HEADER'].pop('CMATERIAL'), document

    reference, original = read(paths['original'])
    require(reference == [5, 1, 0x96, 0x96], 'unexpected original CMATERIAL role or target')
    objects = {row['handle'][2]: row for row in original['OBJECTS'] if 'handle' in row}
    for label, handle in MECHANICAL_TARGETS.items():
        reference, derivative = read(paths[label])
        require(reference == [5, 1, handle, handle] and derivative == original,
                f'{label}: LibreDWG found changes beyond the intended CMATERIAL pointer')
    require(objects[0x98]['object'] == 'MATERIAL' and objects[0x98]['name'] == 'Global'
            and objects[0x97]['object'] == 'MATERIAL' and objects[0x97]['name'] == 'ByBlock'
            and objects[0x15]['object'] == 'LTYPE', 'unexpected reference target kinds')

    materials = {}
    for row in objects.values():
        if row.get('object') != 'LAYER':
            continue
        role, width, target, absolute = row['material']
        require(role == 5 and width == 1 and target == absolute == 0x98
                and row['name'] not in materials, 'unexpected physical LAYER material')
        materials[row['name']] = objects[target]['name']
    require(len(materials) == 6, 'unexpected mechanical LAYER census')
    return materials


def check_mechanical_dxf(directory, ezdxf, layer_materials):
    from io import StringIO
    from ezdxf.lldxf.tags import group_tags
    from ezdxf.lldxf.tagger import ascii_tags_loader, binary_tags_loader

    expected = {'original': None, 'global': 'Global', 'byblock': 'ByBlock', 'retry': 'Global'}
    result = []
    for binary in (False, True):
        encoding = 'binary' if binary else 'ascii'
        for label, name in expected.items():
            path = directory / f'{label}-{encoding}.dxf'
            data = path.read_bytes()
            require(data.startswith(b'AutoCAD Binary DXF\r\n\x1a\0') == binary,
                    f'{path.name}: incorrect encoding')
            tags = list(binary_tags_loader(data) if binary
                        else ascii_tags_loader(StringIO(data.decode('utf-8'))))
            references = [tags[index + 1] for index, tag in enumerate(tags[:-1])
                          if tag == (9, '$CMATERIAL')]
            doc = ezdxf.readfile(path)
            dictionary = doc.rootdict['ACAD_MATERIAL']
            def material_handle(material_name):
                material = dictionary[material_name]
                require(material.dxftype() == 'MATERIAL' and material.dxf.name == material_name
                        and material.dxf.owner == dictionary.dxf.handle
                        and material.get_reactors() == [dictionary.dxf.handle],
                        f'{path.name}: material membership, owner or reactor mismatch')
                return material.dxf.handle

            target = material_handle(name) if name else None
            require(doc.dxfversion == 'AC1024'
                    and dictionary.dxf.owner == doc.rootdict.dxf.handle
                    and references == ([(347, target)] if target else [])
                    and doc.header.get('$CMATERIAL') == target,
                    f'{path.name}: HEADER material reference mismatch')
            layer_targets = {}
            synthetic_seen = False
            for record in group_tags(iter(tags)):
                if record[0] != (0, 'LAYER'):
                    continue
                layer = next(value for code, value in record if code == 2)
                links = [tag for tag in record if tag[0] == 347]
                if layer not in layer_materials:
                    require(layer == '*ADSK_CONSTRAINTS' and not synthetic_seen and not links,
                            f'{path.name}: unexpected LAYER row or material')
                    synthetic_seen = True
                    continue
                layer_target = material_handle(layer_materials[layer])
                require(layer not in layer_targets and links == [(347, layer_target)],
                        f'{path.name}: wrong or duplicate physical LAYER material for {layer}')
                layer_targets[layer] = layer_target
            require(layer_targets.keys() == layer_materials.keys(),
                    f'{path.name}: incomplete original LAYER material census')
            result.append({'case': label, 'encoding': encoding, 'material': name,
                           'target': target, 'layerMaterials': layer_targets, 'sha256': sha(data)})
    return result


def check_mechanical_baseline(cli, paths, directory):
    for binary in (False, True):
        encoding = 'binary' if binary else 'ascii'
        outputs = []
        for label in ('original', 'global'):
            destination = directory / f'baseline-{label}-{encoding}.dxf'
            command = [cli, paths[label], '-y', '-v2010']
            if binary:
                command.append('-b')
            subprocess.run(command + [destination], check=True, stdout=sys.stderr, timeout=30)
            outputs.append(destination.read_bytes())
        require(outputs[0] == outputs[1] and b'$CMATERIAL' not in outputs[1],
                f'{encoding}: baseline no longer reproduces the nondefault loss')


def mechanical_main(argv):
    parser = argparse.ArgumentParser(
        description='Audit strict AC1024 mechanical HEADER material output using a supplied source.',
        epilog='Build libdxfrw_dwg_ac1024_layer_binding_tests with LIBDXFRW_BUILD_TESTS=ON. '
               'Supply a local pinned dwg-verifier checkout, LibreDWG dwgread and ezdxf. '
               'Use --baseline-cli with a pre-fix dwg2dxf to demonstrate the original loss. '
               'All variants are scratch controls. Native reopen and whole-file support stay separate.')
    parser.add_argument('source', type=Path, help=f'Local DWG with SHA-256 {MECHANICAL_SOURCE_SHA256}')
    parser.add_argument('--verifier', required=True, type=Path)
    parser.add_argument('--dwgread', required=True, type=Path)
    parser.add_argument('--adapter-test', required=True, type=Path)
    parser.add_argument('--baseline-cli', type=Path)
    parser.add_argument('--artifacts', type=Path, help='Create this new directory and retain the witnesses')
    args = parser.parse_args(argv)
    try:
        import ezdxf
    except ImportError:
        parser.error('install ezdxf for independent DXF readback')

    try:
        def run_check(directory):
            paths = mechanical_variants(args.source.resolve(strict=True), args.verifier, directory)
            layers = check_mechanical_peer(paths, args.dwgread.resolve(strict=True))
            if args.baseline_cli:
                check_mechanical_baseline(args.baseline_cli.resolve(strict=True), paths, directory)
            subprocess.run([args.adapter_test.resolve(strict=True), '--mechanical-current-material',
                            *paths.values(), directory], check=True, stdout=sys.stderr, timeout=90)
            outputs = check_mechanical_dxf(directory, ezdxf, layers)
            print(json.dumps({
                'sourceSha256': MECHANICAL_SOURCE_SHA256,
                'derivativeSha256': {name: sha(paths[name].read_bytes()) for name in MECHANICAL_TARGETS},
                'baselineLossReproduced': bool(args.baseline_cli),
                'wrongKindPreservedDestination': True,
                'sameAdapterRetrySucceeded': True,
                'changedLayerRefusedAndRetried': True,
                'outputs': outputs,
            }, indent=2))

        if args.artifacts:
            args.artifacts.mkdir()
            run_check(args.artifacts.resolve())
        else:
            with tempfile.TemporaryDirectory(prefix='ac1024-mechanical-material-') as temp:
                run_check(Path(temp))
    except (OSError, ImportError, ValueError, LookupError, subprocess.SubprocessError,
            StopIteration, struct.error, ezdxf.DXFError) as exc:
        parser.exit(1, f'mechanical HEADER material regression refused: {exc}\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__,
        epilog='See mechanical-current-material --help for the source-bound export regression.')
    parser.add_argument('source', type=Path)
    parser.add_argument('decoded_header', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--verifier', required=True, type=Path)
    parser.add_argument('--source-sha256', required=True)
    parser.add_argument('--variant', choices=('zero', 'xor'), required=True)
    args = parser.parse_args()
    try:
        run(args)
    except (OSError, ValueError, StopIteration, struct.error) as exc:
        parser.exit(1, 'refused: {}\n'.format(exc))


if __name__ == '__main__':
    if sys.argv[1:2] == ['mechanical-current-material']:
        mechanical_main(sys.argv[2:])
    else:
        main()
