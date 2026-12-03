#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Recheck pinned codec/LibreCAD HELIX owner evidence; does not run a consumer."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

CODEC = {
    'src/intern/dwgwriter15.cpp': '5ee655b6f9508d68ee5622eac0529fe7adcd449be4518839e7f5d04257908df2',
    'src/drw_base.h': '191d44b6304d00d59e485f8d976132cb4209ea52fa691aeff2a6201d3551baae',
    'src/drw_interface.h': 'd3764a4d504aa8c1ab6e47533cd7aaef98ee4e4cba69d6f4420f4a5942887eec',
    'src/libdxfrw.cpp': '68c47ac0e265a40c509837ee0c1c3c4a1ed56d809e5793e8892c3c4e0448b4b2',
    'src/intern/dwgreader.cpp': '14ed500013c934f93a0edeb48f33be71aca5572738f8eb1c11619e9d2f513fce',
    'src/intern/dwgreader.h': 'd3b89c8b899f677cfe9d599cb8b807450c96d516a0e7a89e8fd92877a59e495f',
    'src/drw_objects.h': '84191e1ef9fc001d50951d31a6f4c8d22b722c79ed562394ed92b4061fc28d41',
    'src/libdwgr.cpp': '221cb808fb75dc9bb6a2b1270b35ce8f8dd32156584dd0089b0b1d9512277f86',
    'src/drw_entities.h': '29ec772727f6296a88887af18c613b48332f05dfb2c38aa820b0c4ff4ac11fdc',
    'tests/dwg_helix_block_callback_tests.cpp': '4cbc07d4075f7a996f7e673db75fdbe5144974943fe42bf82f2c517093c6a818',
    'tests/dxf_spline_helix_dispatch_tests.cpp': '748d089854b498870ae319b1c4832dca1a773a48911983672bc3d0b41b5c644c',
    'tests/run_dwg_helix_block_control.py': '38d5eac228d5257829458653181da5d5c1c1df7858473120e16b0e8c9a428160',
    'tests/fixtures/dxf/ac1015_helix_freecad_control.dxf': 'c465b3699cf24b14f4d9ac96a3b8010a069f664a5d93749aa0de57e2b4ceea1f',
}
CONSUMER = {
    'librecad/src/lib/filters/rs_filterdxfrw.cpp': 'ae598fb0c9d6ac9ed6d0bca3766bf4a2764972e5cbe4f35920509af1f8bf249b',
    'librecad/src/lib/filters/rs_filterdxfrw.h': '7af86b4df4a940e578159c2e77d458cdd7104d4edcd1d367bf7e09a060ba5894',
    'librecad/src/lib/engine/document/entities/rs_spline.h': '0fdcea9ba1e849616c813322a3317b5e662e65c5b6f5cec74a684bc9bda15ecf',
    'librecad/src/lib/engine/rs_vector.h': '1f5020c83738a606c0fcb64a03f5d89fedf58710b40c39a83ef7dc70854bdfc9',
    'librecad/src/lib/filters/tests/helix_tests.cpp': '6d29ef5ce348bdd95cd81d9bd17c010cc324e04e7541ef942690f11d3a4155c4',
    'CMakeLists.txt': 'd84fa53415e720e2e2190f3594dbe3d7816919c389084e2cbfb5e65ca172d95d',
}


def checked_files(root, expected):
    found = {}
    for name, digest in expected.items():
        content = (root / name).read_bytes()
        actual = hashlib.sha256(content).hexdigest()
        if actual != digest:
            raise ValueError(f'{name}: expected {digest}, got {actual}')
        found[name] = content.decode('utf-8')
    return found


def section(text, first, last):
    start = text.index(first)
    return text[start:text.index(last, start + len(first))]


def require(text, fragments):
    for fragment in fragments:
        if fragment not in text:
            raise ValueError(f'missing expected source fragment: {fragment!r}')


def build_input_manifest(codec_root):
    codec_root = codec_root.resolve()
    files = []
    for directory in ('src', 'dwg2dxf', 'cmake'):
        files.extend(path for path in (codec_root / directory).rglob('*') if path.is_file())
    files.extend(codec_root / name for name in ('CMakeLists.txt', 'libdxfrw_sources.cmake'))
    files.sort()
    manifest = ''.join(f"{path.relative_to(codec_root).as_posix()} {hashlib.sha256(path.read_bytes()).hexdigest()}\n" for path in files)
    digest = hashlib.sha256(manifest.encode('utf-8')).hexdigest()
    expected = '8f3835718b60004000f72ca902f505866c8a29845ff28e7426b423a595cc1136'
    if len(files) != 270 or digest != expected:
        raise ValueError(f'codec build-input manifest differs: {len(files)} files, {digest}')
    return {'sha256': digest, 'fileCount': len(files), 'baseCommit': '11b36df6a', 'writerBlob': 'c459a20586c8d47a3c95c1ff2dee9d70ff2272a7', 'status': 'uncommitted frozen snapshot, requires clean commit archive binding'}


def inventory(codec_root, consumer_root, dwgread_json):
    codec_manifest = build_input_manifest(codec_root)
    codec = checked_files(codec_root, CODEC)
    consumer = checked_files(consumer_root, CONSUMER)
    interface = codec['src/drw_interface.h']
    require(interface, ['virtual void addHelix(const DRW_Helix *data) { addSpline(data); }'])
    require(codec['src/drw_entities.h'], ['class DRW_Helix : public DRW_Spline',
        'DRW_Coord axisBasePt;', 'DRW_Coord axisVector;', 'double turnHeight'])
    require(codec['src/intern/dwgreader.cpp'], ['output.appendValue(e, &DRW_Interface::addHelix);'])
    require(codec['src/libdxfrw.cpp'], ['iface->addHelix(&helix);',
        'bool dxfRW::writeSpline(DRW_Spline *ent)', 'bool dxfRW::writeHelix(DRW_Helix *ent)'])
    filter_source = consumer['librecad/src/lib/filters/rs_filterdxfrw.cpp']
    helix = section(filter_source, 'void RS_FilterDXFRW::addHelix(', '\n}')
    require(helix, ['addSpline(data);'])
    conversion = section(filter_source, 'std::unique_ptr<RS_Spline> makeSplineFromDrw(',
                         '\nconstexpr double kTableFallbackDimension')
    require(conversion, ['RS_SplineData data(source.degree, false);',
                         'data.controlPoints.emplace_back(control->x, control->y);'])
    spline_input = section(filter_source, 'void RS_FilterDXFRW::addSpline(',
                           '\n/**\n * Handles a HELIX entity.')
    require(spline_input, ['makeSplineFromDrw(m_currentContainer, *data, data->weightlist)',
                           'm_currentContainer->addEntity(spline.release());'])
    spline_output = section(filter_source, 'void RS_FilterDXFRW::writeSpline(RS_Spline *s)',
                            '\n/**\n * Writes the given spline entity')
    require(spline_output, ['if (m_version == 1009)', 'DRW_Polyline pol;',
        'DRW_Spline sp{};', 'm_dwgW->writeSpline(&sp)', 'm_dxfW->writeSpline(&sp)'])
    require(filter_source, ['case RS2::EntitySpline:\n    writeSpline(static_cast<RS_Spline *>(e));'])
    require(consumer['librecad/src/lib/engine/rs_vector.h'],
            ['RS_Vector(double vx, double vy, double vz=0.0);'])
    require(consumer['librecad/src/lib/engine/document/entities/rs_spline.h'],
            ['struct RS_SplineData', 'std::vector<RS_Vector> controlPoints;'])
    test = consumer['librecad/src/lib/filters/tests/helix_tests.cpp']
    require(test, ['class HelixCapture', 'DXF HELIX is read as typed AcDbHelix',
                   'dwgRW writes HELIX as AcDbHelix custom class'])
    require(consumer['CMakeLists.txt'], ['librecad/src/lib/filters/tests/helix_tests.cpp'])
    seed = codec['tests/fixtures/dxf/ac1015_helix_freecad_control.dxf'].splitlines()
    if len(seed) % 2:
        raise ValueError('odd seed DXF group/value count')
    pairs = [(int(seed[i]), seed[i + 1]) for i in range(0, len(seed), 2)]
    start = pairs.index((0, 'HELIX'))
    end = next(i for i in range(start + 1, len(pairs)) if pairs[i][0] == 0)
    selected = pairs[start:end]
    if (71, '3') not in selected or (73, '13') not in selected:
        raise ValueError('HELIX degree or declared control count changed')
    # Limit the comparison to the SPLINE part, before the AcDbHelix trailer.
    boundary = selected.index((100, 'AcDbHelix'))
    control_z = [float(v) for c, v in selected[:boundary] if c == 30]
    if len(control_z) != 13 or control_z[0] != 0.0 or control_z[-1] != 4.0:
        raise ValueError('selected source control-point Z values changed')
    # Reuse the producer regression's independently decoded membership checks,
    # and separately compare the ODA HELIX control-point Z values to the seed.
    witness_spec = importlib.util.spec_from_file_location(
        'helix_block_control', codec_root / 'tests/run_dwg_helix_block_control.py')
    witness = importlib.util.module_from_spec(witness_spec)
    witness_spec.loader.exec_module(witness)
    witness.verify_dwgread(dwgread_json, 'AC1032')
    decoded = json.loads(dwgread_json.read_text(encoding='utf-8'))
    helix_rows = [r for r in decoded['OBJECTS'] if r.get('entity') == 'HELIX']
    if len(helix_rows) != 1:
        raise ValueError('expected one decoded HELIX')
    helix_row = helix_rows[0]
    decoded_z = [p['z'] for p in helix_row['ctrl_pts']]
    if (helix_row['degree'] != 3 or len(decoded_z) != len(control_z)
            or any(abs(a - b) > 1e-10 for a, b in zip(decoded_z, control_z))):
        raise ValueError('ODA/LibreDWG HELIX control-point Z differs from seed')
    return {
        'schema': 'libdxfrw-p8d6-helix-owner-inventory-v1',
        'codecBuildInputManifest': codec_manifest,
        'consumerCandidate': '4544d679e6e027da37da05aabf9e1a34fed95e53',
        'codecSourceSha256': CODEC,
        'consumerSourceSha256': CONSUMER,
        'selectedSeed': {'degree': 3, 'controlCount': len(control_z),
                         'sourceControlZ': control_z, 'odaLibreDwgControlZ': decoded_z,
                         'libreDwgJsonSha256': hashlib.sha256(dwgread_json.read_bytes()).hexdigest()},
        'comparison': {
            'codec': 'DWG typed dispatch calls addHelix; default adapter fallback calls addSpline. The C++ callback controls use a typed and a spline-only sink, not RS_FilterDXFRW.',
            'consumerImportSource': 'addHelix calls addSpline. For degree 3 with control points, makeSplineFromDrw transfers x and y into RS_Vector; the z constructor argument defaults to zero. The selected seed has nonzero control-point z values.',
            'consumerModelAndSaveSource': 'RS_SplineData records spline controls/knots/weights and has no HELIX trailer fields; the EntitySpline save route uses writeSpline, with an R12 polyline branch. These are source observations, not a tested consumer save.',
            'tests': 'helix_tests.cpp registers typed codec capture/direct-writer tests; its HelixCapture is not RS_FilterDXFRW. Existing tests do not establish that this ODA input was imported, saved, rendered, or edited by the pinned consumer.',
        },
        'limits': ['No live LibreCAD run, native rendering/editing or saved output claim.',
                   'No ABI, full DWG graph or general version-support claim.',
                   'Producer witness requires separate optional ODA/LibreDWG test.'],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--codec-root', type=Path, required=True)
    parser.add_argument('--consumer-root', type=Path, required=True)
    parser.add_argument('--dwgread-json', type=Path, required=True)
    args = parser.parse_args()
    try:
        print(json.dumps(inventory(args.codec_root, args.consumer_root, args.dwgread_json), indent=2))
    except (OSError, ValueError, StopIteration) as exc:
        parser.exit(1, f'inventory failed: {exc}\n')


if __name__ == '__main__':
    main()
