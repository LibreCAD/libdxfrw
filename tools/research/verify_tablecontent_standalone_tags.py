#!/usr/bin/env python3
"""Independently inspect generated standalone TABLECONTENT Unicode tags.

This does not establish a TABLE/extension graph, native semantics, or producer
provenance. Requires the independently installed ezdxf package.
"""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile

import ezdxf

NAME = 'Café Δ'
DESCRIPTION = 'Résumé 表'
BINARY_SIGNATURE = b'AutoCAD Binary DXF\r\n\x1a\x00'


def linked_fields(tags):
    pairs = [(int(tag.code), tag.value) for tag in tags]
    expected = [(100, 'AcDbLinkedData'), (1, NAME), (300, DESCRIPTION)]
    if pairs != expected:
        raise ValueError(f'AcDbLinkedData tags differ: {pairs!r}')
    return {'name': pairs[1][1], 'description': pairs[2][1]}


def inspect(path, binary):
    data = path.read_bytes()
    if data.startswith(BINARY_SIGNATURE) != binary:
        raise ValueError(f'wrong physical encoding: {path}')
    document = ezdxf.readfile(path)
    if document.dxfversion != 'AC1024':
        raise ValueError(f'wrong DXF version: {document.dxfversion}')
    contents = [obj for obj in document.objects if obj.dxftype() == 'TABLECONTENT']
    if len(contents) != 1:
        raise ValueError(f'expected one TABLECONTENT; found {len(contents)}')
    content = contents[0]
    subclasses = [sub for sub in content.xtags.subclasses
                  if sub and sub[0].code == 100 and sub[0].value == 'AcDbLinkedData']
    if len(subclasses) != 1:
        raise ValueError(f'expected one AcDbLinkedData; found {len(subclasses)}')
    fields = linked_fields(subclasses[0])
    table_count = sum(1 for entity in document.entitydb.values()
                      if entity.is_alive and entity.dxftype() == 'ACAD_TABLE')
    if table_count:
        raise ValueError('unexpected TABLE association in standalone control')
    root = document.rootdict
    if content.dxf.owner != root.dxf.handle:
        raise ValueError('standalone object owner differs from root dictionary')
    root_entries = [name for name, value in root.items()
                    if value.dxf.handle == content.dxf.handle]
    if root_entries:
        raise ValueError('unexpected root-dictionary membership')
    return {'encoding': 'Binary' if binary else 'ASCII',
            'sha256': hashlib.sha256(data).hexdigest(),
            'dxfVersion': document.dxfversion,
            'contentObjects': len(contents), 'linkedDataSubclasses': len(subclasses),
            'linkedDataFields': fields, 'tableCount': table_count,
            'outputHandle': content.dxf.handle, 'outputOwner': content.dxf.owner,
            'ownerIsRootDictionary': True, 'rootEntriesToContent': len(root_entries)}


def self_test():
    from ezdxf.lldxf.types import DXFTag
    correct = [DXFTag(100, 'AcDbLinkedData'), DXFTag(1, NAME), DXFTag(300, DESCRIPTION)]
    linked_fields(correct)
    mutants = [correct[:-1], correct + [correct[-1]],
               [correct[0], correct[2], correct[1]],
               [correct[0], DXFTag(1, 'changed'), correct[2]],
               [DXFTag(100, 'WrongSubclass'), correct[1], correct[2]]]
    for mutant in mutants:
        try:
            linked_fields(mutant)
        except ValueError:
            continue
        raise ValueError('mutated linked-data tags accepted')
    return len(mutants)


def physical_negative_controls(inputs):
    # Alter only a Unicode payload byte in actual emitted files, without
    # touching either source file. Both readers must reject both fields.
    count = 0
    with tempfile.TemporaryDirectory(prefix='tablecontent-peer-negative-') as tmp:
        for path, binary in inputs:
            data = path.read_bytes()
            for value in (NAME, DESCRIPTION):
                token = value.encode('utf-8')
                if data.count(token) != 1:
                    raise ValueError('expected exactly one physical string occurrence')
                mutant = Path(tmp) / ('binary.dxf' if binary else 'ascii.dxf')
                mutant.write_bytes(data.replace(token, b'X' + token[1:], 1))
                try:
                    inspect(mutant, binary)
                except ValueError as exc:
                    if 'AcDbLinkedData tags differ' not in str(exc):
                        raise
                else:
                    raise ValueError('mutated physical metadata was accepted')
                count += 1
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ascii', type=Path)
    parser.add_argument('binary', type=Path)
    args = parser.parse_args()
    result = {'schema': 'generated-tablecontent-standalone-tags-v1',
              'ezdxfVersion': ezdxf.__version__,
              'inMemoryNegativeControls': self_test(),
              'physicalNegativeControls': physical_negative_controls([(args.ascii, False), (args.binary, True)]),
              'outputs': [inspect(args.ascii, False), inspect(args.binary, True)],
              'limits': ['Standalone generated object only; no linked TABLE graph.',
                         'No native CAD, producer provenance, version-wide or rendering claim.']}
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
