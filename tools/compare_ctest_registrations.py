#!/usr/bin/env python3
"""Compare generated CTest commands and properties, including unbuilt tests.

The comparison uses CMake-generated registration text rather than CTest's JSON
view, which omits executable commands when the executable has not been built.
Configure comparable builds first. Build/source paths and CMake backtrace
provenance are normalized; all other registration text and order are retained.
"""
import argparse
import difflib
import gzip
from pathlib import Path
import re
import shlex
import sys

BACKTRACE = re.compile(r' _BACKTRACE_TRIPLES "[^\"]*"\)$')
NAME = re.compile(r'^(?:add_test|set_tests_properties)\("([^\"]+)"')


def capture(build):
    build = Path(build).resolve()
    root = build / 'CTestTestfile.cmake'
    if not root.is_file():
        raise ValueError(f'missing generated CTest file: {root}')
    header = root.read_text().splitlines()
    source_lines = [x[len('# Source directory: '):] for x in header
                    if x.startswith('# Source directory: ')]
    build_lines = [x[len('# Build directory: '):] for x in header
                   if x.startswith('# Build directory: ')]
    if len(source_lines) != 1 or len(build_lines) != 1:
        raise ValueError('expected source and build directory metadata')
    source, generated_build = source_lines[0], build_lines[0]
    aliases = {str(build), generated_build}
    aliases.update(x.replace('/private/tmp/', '/tmp/') for x in list(aliases))
    aliases.update(x.replace('/tmp/', '/private/tmp/', 1)
                   for x in list(aliases) if x.startswith('/tmp/'))
    paths = [(x, '<BUILD>') for x in aliases]
    paths += [(source, '<SOURCE>')]
    paths.sort(key=lambda x: len(x[0]), reverse=True)
    records, tests, properties, visited = [], [], [], set()

    def visit(file):
        file = file.resolve()
        if file in visited:
            raise ValueError(f'duplicate CTest traversal: {file}')
        visited.add(file)
        if not file.is_file():
            return
        for line in file.read_text().splitlines():
            if line.startswith(('add_test(', 'set_tests_properties(')):
                match = NAME.match(line)
                if not match:
                    raise ValueError(f'unsupported registration: {line}')
                if line.startswith('add_test('):
                    tests.append(match.group(1))
                else:
                    properties.append(match.group(1))
                    if '_BACKTRACE_TRIPLES' in line:
                        line, count = BACKTRACE.subn(')', line)
                        if count != 1:
                            raise ValueError('unsupported backtrace property')
                for old, new in paths:
                    line = line.replace(old, new)
                records.append(line)
            elif line.startswith('subdirs('):
                for child in shlex.split(line[len('subdirs('):-1]):
                    visit(file.parent / child / 'CTestTestfile.cmake')
            elif line and not line.startswith('#'):
                raise ValueError(f'unsupported CTest directive: {line}')

    visit(root)
    if not tests or len(set(tests)) != len(tests) or tests != properties:
        raise ValueError('test names and property registrations do not match')
    return ('\n'.join(records) + '\n').encode(), len(tests)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', required=True, help='configured build directory')
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument('--write-baseline', help='write deterministic gzip snapshot')
    action.add_argument('--baseline', help='compare against gzip snapshot')
    args = parser.parse_args()
    try:
        current, count = capture(args.build)
        if args.write_baseline:
            Path(args.write_baseline).write_bytes(gzip.compress(current, mtime=0))
            print(f'Captured {count} test commands and property sets')
            return 0
        baseline = gzip.decompress(Path(args.baseline).read_bytes())
        if baseline == current:
            print(f'PASS: {count} test commands and property sets match')
            return 0
        diff = difflib.unified_diff(baseline.decode().splitlines(),
                                    current.decode().splitlines(),
                                    fromfile='baseline', tofile='current', lineterm='')
        print('\n'.join(list(diff)[:100]), file=sys.stderr)
        print('FAIL: test registrations differ', file=sys.stderr)
        return 1
    except (OSError, ValueError) as exc:
        print(f'FAIL: {exc}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
