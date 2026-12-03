#!/usr/bin/env python3
"""Opt-in independent inspection of a scoped LibreCAD HATCH regression.

The input is reconstructed from a hash-pinned C++ test literal. Physical source
roles are checked before ordinary peer model setup. Negatives are peer-saved
copies after decoded-model edits; they are not producer or consumer-failure tests.
"""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import sys
import ezdxf


class EvidenceError(Exception):
    pass


def require(condition, message):
    if not condition:
        raise EvidenceError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def source_from_test(path, expected_hash, source_output, expected_source):
    require(digest(path) == expected_hash, 'consumer test hash')
    text = Path(path).read_text()
    anchor = 'TEST_CASE("DXF export reports hatch deassociation and retains unrelated reactors"'
    require(text.count(anchor) == 1, 'test anchor')
    start = text.index('  writeText(src,', text.index(anchor)) + len('  writeText(src,')
    end = text.index(');', start)
    expr = text[start:end]
    pattern = r'"(?:[^"\\]|\\.)*"'
    literals = re.findall(pattern, expr)
    require(literals and not re.sub(pattern, '', expr).strip(), 'source literal')
    source = ''.join(ast.literal_eval(token) for token in literals).encode('utf-8')
    require(hashlib.sha256(source).hexdigest() == expected_source, 'source hash')
    Path(source_output).write_bytes(source)
    lines = source.decode('ascii').splitlines()
    require(len(lines) % 2 == 0, 'source tag framing')
    pairs = [(int(lines[i].strip()), lines[i+1].strip()) for i in range(0, len(lines), 2)]
    records = []
    for code, value in pairs:
        if code == 0:
            records.append([(code, value)])
        else:
            require(records, 'source record framing')
            records[-1].append((code, value))
    entities = [r for r in records if r[0][1] in ('LWPOLYLINE', 'LINE', 'HATCH')]
    require([r[0][1] for r in entities] == ['LWPOLYLINE', 'LINE', 'HATCH', 'HATCH'], 'source inventory')
    boundary, line, *hatches = entities
    require([v for c, v in boundary if c == 5] == ['B0'], 'source boundary handle')
    require([v for c, v in line if c == 5] == ['B2'], 'source line handle')
    require([v for c, v in boundary if c == 102] == ['{ACAD_REACTORS', '}'], 'source reactor scope')
    begin = boundary.index((102, '{ACAD_REACTORS'))
    finish = boundary.index((102, '}'), begin)
    require(boundary[begin+1:finish] == [(330, 'B1'), (330, 'B3'), (330, 'B2')], 'source reactor roles')
    for record, handle in zip(hatches, ('B1', 'B3')):
        require([v for c, v in record if c == 5] == [handle], 'source hatch handle')
        require([v for c, v in record if c == 71] == ['1'], 'source association')
        require([v for c, v in record if c == 97] == ['1'], 'source boundary count')
        pos = record.index((97, '1'))
        require(record[pos+1] == (330, 'B0'), 'source boundary target')
    # A headerless test input is interpreted as AC1009 by this peer. Record,
    # rather than mistake for source wire evidence, its normalized model value.
    modeled = ezdxf.readfile(source_output)
    modeled_hatches = list(modeled.modelspace().query('HATCH'))
    require(modeled.dxfversion == 'AC1009' and len(modeled_hatches) == 2, 'source peer version/inventory')
    modeled_values = [int(h.dxf.associative) for h in modeled_hatches]
    require(modeled_values == [0, 0], 'source peer normalization changed')
    return {'sourceSha256': digest(source_output), 'reconstructedFromTestLiteral': True,
            'physicalAssociativeValues': [1, 1], 'physicalBoundaryTargets': ['B0', 'B0'],
            'physicalBoundaryReactors': ['B1', 'B3', 'B2'], 'peerAssumedVersion': 'AC1009',
            'peerModeledAssociativeValues': modeled_values,
            'normalizationLimit': 'Peer model differs from physical source value; cause not established and raw source roles are not inferred from peer model.'}


def inspect(path, copied):
    require(not Path(path).read_bytes().startswith(b'AutoCAD Binary DXF'), 'physical encoding')
    d = ezdxf.readfile(path)
    require(d.dxfversion == 'AC1021', 'version')
    entities = list(d.modelspace())
    lines = [e for e in entities if e.dxftype() == 'LINE']
    boundaries = [e for e in entities if e.dxftype() == 'LWPOLYLINE']
    hatches = [e for e in entities if e.dxftype() == 'HATCH']
    require(len(lines) == 1 and len(boundaries) == (2 if copied else 1)
            and len(hatches) == (3 if copied else 2)
            and len(entities) == len(lines)+len(boundaries)+len(hatches), 'output inventory')
    line = lines[0]
    require(tuple(line.dxf.start) == (0., 20., 0.) and tuple(line.dxf.end) == (10., 20., 0.), 'line geometry')
    owner = d.modelspace().block_record.dxf.handle
    require(all(e.dxf.owner == owner for e in entities), 'owner')
    handles = [e.dxf.handle for e in entities]
    require(all(handles) and len(set(handles)) == len(handles), 'unique handles')
    positions = []
    for boundary in boundaries:
        require(boundary.closed, 'closed boundary')
        require(boundary.get_reactors() == [line.dxf.handle], 'unrelated reactor')
        xy = [(float(x), float(y)) for x,y in boundary.get_points('xy')]
        require(len(xy) == 4, 'boundary vertices')
        origin = xy[0][0]
        require(origin in (0., 20.) and xy == [(origin, 0.), (origin+10., 0.), (origin+10., 10.), (origin, 10.)], 'boundary geometry')
        positions.append(origin)
    require(sorted(positions) == ([0., 20.] if copied else [0.]), 'boundary positions')
    hatch_positions = []
    for hatch in hatches:
        require(int(hatch.dxf.associative) == 0, 'deassociation')
        require(len(hatch.paths.paths) == 1, 'hatch path count')
        path0 = hatch.paths.paths[0]
        require(not path0.source_boundary_objects, 'hatch source references')
        require(hasattr(path0, 'edges') and len(path0.edges) == 4, 'hatch edges')
        edges = path0.edges
        require(all(type(edge).__name__ == 'LineEdge' for edge in edges), 'hatch edge types')
        origin = float(edges[0].start.x)
        expected = [((origin, 0.), (origin+10., 0.)), ((origin+10., 0.), (origin+10., 10.)),
                    ((origin+10., 10.), (origin, 10.)), ((origin, 10.), (origin, 0.))]
        require(origin in (0.,20.) and [(tuple(e.start),tuple(e.end)) for e in edges] == expected, 'hatch geometry')
        hatch_positions.append(origin)
    require(sorted(hatch_positions) == ([0.,0.,20.] if copied else [0.,0.]), 'hatch positions')
    audit = d.audit()
    require(not audit.errors and not audit.fixes, 'peer audit')
    return {'lineHandle': line.dxf.handle, 'boundaryPositions': sorted(positions),
            'hatchPositions': sorted(hatch_positions), 'associative': [0]*len(hatches),
            'peerAuditErrors': len(audit.errors), 'peerAuditFixes': len(audit.fixes)}


def check(path, copied, out):
    before = digest(path)
    result = inspect(path, copied)
    negatives = []
    for mutation, expected in (('association', 'deassociation'), ('reactor', 'unrelated reactor')):
        d = ezdxf.readfile(path)
        entities = list(d.modelspace())
        if mutation == 'association':
            next(e for e in entities if e.dxftype() == 'HATCH').dxf.associative = 1
        else:
            next(e for e in entities if e.dxftype() == 'LWPOLYLINE').set_reactors(['FFFFFFFE'])
        target = out / ('negative-' + Path(path).parent.name + '-' + Path(path).stem + '-' + mutation + '.dxf')
        d.saveas(target)
        try:
            inspect(target, copied)
        except EvidenceError as exc:
            require(str(exc) == expected, 'negative failed for unrelated reason')
        else:
            raise EvidenceError('negative unexpectedly passed')
        require(digest(path) == before, 'original changed')
        inspect(path, copied)
        negatives.append({'mutation': mutation, 'peerSavedPath': str(target), 'sha256': digest(target),
                          'rejectedFor': expected, 'freshOriginalRetry': 'PASS'})
    return {'path': str(path), 'sha256': before, 'readback': result, 'negatives': negatives}


def main():
    parser = argparse.ArgumentParser()
    for name in ('test-source', 'expected-test-sha256', 'source-output', 'expected-source-sha256',
                 'bundled-initial', 'bundled-copy', 'system-initial', 'system-copy', 'output'):
        parser.add_argument('--'+name, required=True)
    args = parser.parse_args()
    require(ezdxf.__version__ == '1.4.5', 'peer version')
    inputs = [args.bundled_initial, args.bundled_copy, args.system_initial, args.system_copy]
    require(len({Path(path).resolve() for path in inputs}) == 4, 'witness paths must be distinct')
    out = Path(args.output).parent
    require(out.is_dir(), 'output directory')
    source = source_from_test(args.test_source, args.expected_test_sha256,
                              args.source_output, args.expected_source_sha256)
    files = [check(path, bool(i%2), out) for i,path in enumerate(inputs)]
    for i in range(2):
        left, right = files[i]['readback'], files[i+2]['readback']
        require(left['boundaryPositions'] == right['boundaryPositions']
                and left['hatchPositions'] == right['hatchPositions']
                and left['associative'] == right['associative'], 'provider disagreement')
    Path(args.output).write_text(json.dumps({'peerVersion': ezdxf.__version__, 'source': source, 'files': files,
        'limits': ['generated headerless source; physical tags are checked before peer normalization',
                   'all outputs intentionally deassociated; no preserved native associativity is claimed',
                   'negatives are peer-saved files after decoded edits, not producer inputs or consumer refusal tests',
                   'no native rendering or GUI workflow qualification']}, indent=2)+'\n')
    print('PASS: physical source roles, four peer outputs and eight peer-saved negatives with fresh retries')


if __name__ == '__main__':
    try:
        main()
    except (EvidenceError, OSError, ValueError) as exc:
        print('FAIL:', exc, file=sys.stderr)
        sys.exit(1)
