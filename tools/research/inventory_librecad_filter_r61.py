#!/usr/bin/env python3
"""Read-only inventory of a pinned LibreCAD filter and provider build records.

Requires the archive-verified consumer source, both existing Ninja build trees,
and headers installed from the selected current standalone codec. No source or
build file is written. Preprocessing inspects the actual compile command; an
optional syntax check compiles the exact filter without producing an object.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

FILES = (
    'librecad/src/lib/filters/rs_filterdxfrw.cpp',
    'librecad/src/lib/filters/rs_filterdxfrw.h',
    'librecad/src/lib/filters/lc_dwg_material_plan.cpp',
    'librecad/src/lib/filters/lc_dwg_material_plan.h',
    'librecad/src/lib/engine/document/lc_dwgadvancedmetadata.h',
    'librecad/src/lib/filters/tests/dxf_roundtrip_tests.cpp',
    'CMakeLists.txt',
)
EXPECTED_FILTER_BLOB = '7a30419b66fa043bb16f46c3ad1f91c6c8467bca'


def run(command, cwd=None):
    result = subprocess.run(command, cwd=cwd, stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, text=True, check=False)
    if result.returncode:
        raise RuntimeError(f'{command[0]} failed ({result.returncode}): {result.stderr[-3000:]}')
    return result.stdout


def hash_file(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git_blob(data):
    return hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest()


def command_for_filter(build):
    rows = json.loads(run(['ninja', '-C', str(build), '-t', 'compdb']))
    rows = [row for row in rows if row['file'].endswith('/rs_filterdxfrw.cpp')
            and row.get('output', '').startswith('CMakeFiles/librecad_lib.dir/')]
    if len(rows) != 1:
        raise ValueError(f'expected one filter command, got {len(rows)} in {build}')
    return rows[0]


def compiler_args(row, old_include=None, current_include=None):
    args = shlex.split(row['command'])
    cleaned = []
    i = 0
    replacements = 0
    while i < len(args):
        arg = args[i]
        if arg in ('-o', '-MF', '-MT', '-MQ'):
            i += 2
            continue
        if arg in ('-c', '-MD', '-MMD', '-MP'):
            i += 1
            continue
        if old_include and arg == old_include:
            arg = current_include
            replacements += 1
        cleaned.append(arg)
        i += 1
    if old_include and replacements != 1:
        raise ValueError(f'expected one installed include replacement, got {replacements}')
    return cleaned


def macros(args, cwd):
    output = run(args + ['-dM', '-E'], cwd=cwd)
    return sorted(line for line in output.splitlines()
                  if line.startswith('#define LIBDXFRW_HAS_')
                  or line.startswith('#define LIBRECAD_HAS_DWG_DEFAULT_MATERIAL_PLAN')
                  or line.startswith('#define LIBRECAD_SYSTEM_LIBDXFRW'))


def fanout(build, header):
    proc = subprocess.Popen(['ninja', '-C', str(build), '-t', 'deps'],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    current = None
    matching = []
    total = 0
    for line in proc.stdout:
        if line and not line[0].isspace():
            current = line.strip()
            total += 1
        elif line.strip() == str(header):
            if not current or '(VALID)' not in current:
                raise ValueError('metadata dependency record is missing or stale')
            matching.append(current.split(': #deps ', 1)[0])
    _, errors = proc.communicate()
    if proc.returncode:
        raise RuntimeError(f'ninja deps failed: {errors[-1000:]}')
    return {'allDependencyRecords': total, 'metadataDependentValidRecords': len(matching),
            'metadataDependentObjects': sorted(matching)}


def direct_includes(root, header):
    matches = []
    pattern = re.compile(r'^\s*#\s*include\s*[<"]' + re.escape(header) + r'[>"]', re.M)
    for path in (root / 'librecad/src').rglob('*'):
        if path.is_file() and path.suffix in ('.cpp', '.h', '.hpp', '.cc'):
            try:
                contents = path.read_text(encoding='utf-8')
            except (UnicodeError, OSError):
                continue
            if pattern.search(contents):
                matches.append(str(path.relative_to(root)))
    return sorted(matches)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--consumer', type=Path, required=True)
    parser.add_argument('--system-build', type=Path, required=True)
    parser.add_argument('--bundled-build', type=Path, required=True)
    parser.add_argument('--historical-system-include', required=True)
    parser.add_argument('--current-system-include', required=True)
    parser.add_argument('--syntax-check', action='store_true')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = args.consumer.resolve()
    data = {name: {'sha256': hash_file(root / name),
                   'gitBlob': git_blob((root / name).read_bytes())}
            for name in FILES}
    if data[FILES[0]]['gitBlob'] != EXPECTED_FILTER_BLOB:
        raise ValueError('consumer filter differs from the pinned archive')
    system = command_for_filter(args.system_build.resolve())
    bundled = command_for_filter(args.bundled_build.resolve())
    selected = {
        'historicalSystem': (system, compiler_args(system)),
        'currentSystemHeaders': (system, compiler_args(system, args.historical_system_include,
                                                       args.current_system_include)),
        'bundled': (bundled, compiler_args(bundled)),
    }
    builds = {}
    for name, (row, command) in selected.items():
        definitions = macros(command, row['directory'])
        syntax = 'not run'
        if args.syntax_check:
            run(command + ['-fsyntax-only'], cwd=row['directory'])
            syntax = 'passed'
        include_flags = []
        options = []
        iterator = iter(command[1:])
        for item in iterator:
            if item in ('-I', '-isystem', '-idirafter', '-iframework', '-F', '-isysroot'):
                include_flags.extend((item, next(iterator)))
            elif item.startswith(('-I', '-F')) and len(item)>2:
                include_flags.append(item)
            elif item.startswith(('-D', '-std=', '-O', '-g')):
                options.append(item)
        builds[name] = {
            'buildDirectory': row['directory'], 'output': row['output'],
            'compiler': command[0], 'compilerOptions': options, 'includeSearchFlags': include_flags,
            'commandSha256': hashlib.sha256(row['command'].encode()).hexdigest(),
            'effectiveCommandSha256': hashlib.sha256(json.dumps(command).encode()).hexdigest(),
            'effectiveDefinitions': definitions,
            'materialPlanEnabled': '#define LIBRECAD_HAS_DWG_DEFAULT_MATERIAL_PLAN 1' in definitions,
            'syntaxCheck': syntax,
        }
    metadata = (root / FILES[4]).resolve()
    report = {'schema': 'librecad-r61-filter-inventory-v1',
              'consumer': str(root), 'files': data, 'builds': builds,
              'directIncludes': {
                  'lc_dwgadvancedmetadata.h': direct_includes(root, 'lc_dwgadvancedmetadata.h'),
                  'lc_dwg_material_plan.h': direct_includes(root, 'lc_dwg_material_plan.h')},
              'dependencyFanout': {
                  'historicalSystem': fanout(args.system_build.resolve(), metadata),
                  'bundled': fanout(args.bundled_build.resolve(), metadata)},
              'notes': ['Fanout is valid Ninja dependency records in these historical builds, not a universal count.',
                        'Current headers are substituted in the exact historical compile command; this is not a new configured or linked consumer.']}
    args.output.write_text(json.dumps(report, indent=2) + '\n')
    print('Filter/provider inventory PASS:', args.output)
    for name, item in builds.items():
        print(name, 'capability definitions', len(item['effectiveDefinitions']),
              'material plan', item['materialPlanEnabled'], 'syntax', item['syntaxCheck'])
    for name, item in report['dependencyFanout'].items():
        print(name, 'metadata dependency records', item['metadataDependentValidRecords'])


if __name__ == '__main__':
    main()
