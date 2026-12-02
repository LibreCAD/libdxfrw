#!/usr/bin/env python3
"""Opt-in independent semantic check of four generated AC1032 DXF witnesses.

Negative controls include physical group-340 mutations and decoded-object
mutations; each retries by reopening the original bytes. They do not establish
general malformed-file handling or native rendering.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import ezdxf


class EvidenceError(Exception):
    pass


def require(condition, message):
    if not condition:
        raise EvidenceError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def xyz(value):
    return tuple(float(v) for v in value)


def check_format(path, binary):
    signature = b"AutoCAD Binary DXF\r\n\x1a\x00"
    with Path(path).open('rb') as stream:
        require(stream.read(len(signature)).startswith(signature) == binary, 'physical encoding')


def verify_image(doc):
    require(doc.dxfversion == 'AC1032', 'version')
    entities = list(doc.modelspace())
    require(len(entities) == 1 and entities[0].dxftype() == 'IMAGE', 'image inventory')
    image = entities[0]
    require(image.dxf.owner == doc.modelspace().block_record.dxf.handle, 'image owner')
    require(xyz(image.dxf.insert) == (1., 2., 3.), 'image insertion')
    require(xyz(image.dxf.u_pixel) == (1., 0., 0.) and xyz(image.dxf.v_pixel) == (0., 1., 0.), 'image axes')
    require(xyz(image.dxf.image_size) == (640., 480., 0.), 'image size')
    require((image.dxf.clipping, image.dxf.brightness, image.dxf.contrast, image.dxf.fade, image.dxf.clip_mode)
            == (1, 61, 72, 13, 1), 'image fields')
    require([tuple(v) for v in image.boundary_path] == [(0., 0.), (640., 0.), (640., 480.)], 'image clip')
    target = doc.entitydb.get(image.dxf.image_def_handle)
    require(target is not None and target.dxftype() == 'IMAGEDEF', 'image target')
    dictionary = doc.rootdict.get('ACAD_IMAGE_DICT')
    require(dictionary is not None and dictionary.dxftype() == 'DICTIONARY', 'image dictionary')
    require(dictionary.dxf.owner == doc.rootdict.dxf.handle, 'image dictionary owner')
    require(target.dxf.owner == dictionary.dxf.handle, 'image definition owner')
    require(dictionary.get('version-matrix-image') is target, 'image dictionary target')
    require(target.dxf.filename == 'version-matrix-image.png'
            and xyz(target.dxf.image_size) == (640., 480., 0.)
            and xyz(target.dxf.pixel_size) == (.25, .5, 0.)
            and (target.dxf.loaded, target.dxf.resolution_units) == (1, 5), 'image definition fields')
    reactor = doc.entitydb.get(image.dxf.image_def_reactor_handle)
    require(reactor is not None and reactor.dxftype() == 'IMAGEDEF_REACTOR', 'image reactor')
    require(reactor.dxf.owner == image.dxf.handle and reactor.dxf.image_handle == image.dxf.handle, 'image reactor owner')
    require(target.reactors is not None and list(target.reactors.get()) == [reactor.dxf.handle], 'image reactor membership')
    handles = [image.dxf.handle, target.dxf.handle, reactor.dxf.handle, dictionary.dxf.handle]
    require(all(handles) and len(set(handles)) == len(handles), 'image unique handles')
    return image, reactor


def verify_underlays(doc):
    require(doc.dxfversion == 'AC1032', 'version')
    entities = list(doc.modelspace())
    kinds = ('PDF', 'DGN', 'DWF')
    require(len(entities) == 3 and {e.dxftype() for e in entities} == {k + 'UNDERLAY' for k in kinds}, 'underlay inventory')
    by_type = {e.dxftype(): e for e in entities}
    all_handles = []
    for index, kind in enumerate(kinds):
        entity = by_type[kind + 'UNDERLAY']
        require(entity.dxf.owner == doc.modelspace().block_record.dxf.handle, 'underlay owner')
        require(xyz(entity.dxf.insert) == (10. + index, 20. + index, 30. + index), 'underlay insertion')
        require((entity.dxf.scale_x, entity.dxf.scale_y, entity.dxf.scale_z, entity.dxf.rotation)
                == (2. + index, 3. + index, 1., 15. + index), 'underlay transform')
        require((entity.dxf.flags, entity.dxf.contrast, entity.dxf.fade) == (18, 70 + index, 10 + index), 'underlay fields')
        require([tuple(v) for v in entity.boundary_path] == [(1., 2.), (3., 4.)], 'underlay clip')
        target = doc.entitydb.get(entity.dxf.underlay_def_handle)
        require(target is not None and target.dxftype() == kind + 'DEFINITION', 'underlay target')
        dictionary = doc.rootdict.get('ACAD_' + kind + 'DEFINITIONS')
        require(dictionary is not None and dictionary.dxftype() == 'DICTIONARY', 'underlay dictionary')
        require(dictionary.dxf.owner == doc.rootdict.dxf.handle, 'underlay dictionary owner')
        require(target.dxf.owner == dictionary.dxf.handle, 'underlay definition owner')
        require(dictionary.get('SOURCE_UNDERLAY') is target, 'underlay dictionary target')
        require(target.dxf.filename == f'underlay-{index}.source' and target.dxf.name == f'sheet-{index}', 'underlay definition fields')
        all_handles += [entity.dxf.handle, target.dxf.handle, dictionary.dxf.handle]
    require(all(all_handles) and len(set(all_handles)) == len(all_handles), 'underlay unique handles')
    return by_type['PDFUNDERLAY']


def check_one(path, binary, kind, negative_directory):
    check_format(path, binary)
    verify = verify_image if kind == 'image' else verify_underlays
    original = ezdxf.readfile(path)
    verify(original)
    audit = original.audit()
    require(not audit.errors and not audit.fixes, 'peer audit')
    # Mutate only the physical group-340 target lexeme, preserving its length
    # and encoding, then reopen those changed bytes through the peer. The
    # IMAGE loader may discard a dangling entity; that is an inventory failure,
    # not a claim that it preserves an invalid reference in its object model.
    selected = list(original.modelspace())[0]
    target = selected.dxf.image_def_handle if kind == 'image' else selected.dxf.underlay_def_handle
    replacement = next((c * len(target) for c in 'FEDCBA' if original.entitydb.get(c * len(target)) is None), None)
    require(replacement is not None and replacement != target, 'no unused negative target')
    prefix = b'\x54\x01' if binary else b'340\n'
    suffix = b'\0' if binary else b'\n'
    pattern = prefix + target.encode('ascii') + suffix
    substitute = prefix + replacement.encode('ascii') + suffix
    raw = Path(path).read_bytes()
    require(raw.count(pattern) == 1 and len(pattern) == len(substitute), 'ambiguous physical target')
    negative_path = negative_directory / ('negative-missing-target-' + Path(path).name)
    negative_path.write_bytes(raw.replace(pattern, substitute, 1))
    check_format(negative_path, binary)
    expected = 'image inventory' if kind == 'image' else 'underlay target'
    try:
        verify(ezdxf.readfile(negative_path))
    except EvidenceError as exc:
        require(str(exc) == expected, 'physical negative rejected for unrelated reason')
    else:
        raise EvidenceError('physical negative unexpectedly passed')
    verify(ezdxf.readfile(path))
    negatives = [{'physicalMutation': 'group-340 target', 'replacement': replacement,
                  'path': str(negative_path), 'sha256': digest(negative_path),
                  'rejectedFor': expected, 'freshOriginalRetry': 'PASS'}]
    for mutation in ('target', 'owner'):
        decoded = ezdxf.readfile(path)
        if kind == 'image':
            image, reactor = verify_image(decoded)
            if mutation == 'target':
                image.dxf.image_def_handle = 'FFFFFFFE'
                expected = 'image target'
            else:
                reactor.dxf.owner = 'FFFFFFFE'
                expected = 'image reactor owner'
        else:
            entity = verify_underlays(decoded)
            if mutation == 'target':
                entity.dxf.underlay_def_handle = 'FFFFFFFE'
                expected = 'underlay target'
            else:
                decoded.entitydb.get(entity.dxf.underlay_def_handle).dxf.owner = 'FFFFFFFE'
                expected = 'underlay definition owner'
        try:
            verify(decoded)
        except EvidenceError as exc:
            require(str(exc) == expected, 'negative rejected for unrelated reason')
        else:
            raise EvidenceError('negative unexpectedly passed')
        verify(ezdxf.readfile(path))  # fresh read of corrected original bytes
        negatives.append({'decodedMutation': mutation, 'rejectedFor': expected, 'freshOriginalRetry': 'PASS'})
    return {'path': str(path), 'sha256': digest(path), 'physicalEncoding': 'binary' if binary else 'ascii',
            'auditErrors': len(audit.errors), 'auditFixes': len(audit.fixes), 'negativeControls': negatives}


def main():
    parser = argparse.ArgumentParser()
    for option in ('image-ascii', 'image-binary', 'underlay-ascii', 'underlay-binary',
                   'witness-source', 'underlay-source', 'expected-witness-sha256', 'expected-underlay-sha256', 'output'):
        parser.add_argument('--' + option, required=True)
    parser.add_argument('--expected-ezdxf-version', default='1.4.5')
    args = parser.parse_args()
    require(ezdxf.__version__ == args.expected_ezdxf_version, 'unexpected peer version')
    require(digest(args.witness_source) == args.expected_witness_sha256, 'IMAGE author source hash')
    require(digest(args.underlay_source) == args.expected_underlay_sha256, 'UNDERLAY author source hash')
    negative_directory = Path(args.output).parent
    require(negative_directory.is_dir(), 'output directory missing')
    files = [check_one(args.image_ascii, False, 'image', negative_directory),
             check_one(args.image_binary, True, 'image', negative_directory),
             check_one(args.underlay_ascii, False, 'underlay', negative_directory),
             check_one(args.underlay_binary, True, 'underlay', negative_directory)]
    result = {'ezdxfVersion': ezdxf.__version__, 'imageAuthorSha256': args.expected_witness_sha256,
              'underlayAuthorSha256': args.expected_underlay_sha256, 'files': files,
              'limits': ['generated outputs only; not native producer, rendering, edit or save qualification',
                         'physical group-340 negative is independently reopened; other mutations are decoded in memory; retries reopen original bytes',
                         'staged write refusal and same-adapter retry are covered separately by the registered tests']}
    Path(args.output).write_text(json.dumps(result, indent=2) + '\n')
    print('PASS: four AC1032 peer files, four physical target and eight decoded target/owner negatives and fresh retries')


if __name__ == '__main__':
    try:
        main()
    except (EvidenceError, OSError, ValueError) as exc:
        print('FAIL:', exc, file=sys.stderr)
        sys.exit(1)
