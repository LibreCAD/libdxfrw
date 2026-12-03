#!/usr/bin/env python3
"""Compare public annotation behavior without asserting full C++14 support.

Requires a local Git baseline and both requested C++ compilers. The complete
legacy adapter is expected to retain unrelated C++14 errors until its public
types and language features are migrated. This is a focused portability probe,
not a shipped ABI or complete-library qualification.
"""
import argparse
import hashlib
import json
import re
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADERS = ('drw_classes.h', 'drw_dxf_extrusion.h', 'drw_entities.h',
           'drw_header.h', 'drw_objects.h', 'libdwgr.h', 'libdxfrw.h')
ADAPTER = ROOT / 'tools/research/cxx14_abi_probe/legacy_adapter.cpp'


def run(command, *, source=None):
    return subprocess.run(command, cwd=str(ROOT), input=source, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, timeout=120)


def checked(command, *, source=None):
    proc = run(command, source=source)
    if proc.returncode:
        raise RuntimeError('command failed: {}\n{}'.format(' '.join(map(str, command)),
                                                           proc.stderr.decode(errors='replace')[-3000:]))
    return proc.stdout


def errors(proc):
    lines = [line.split('error:', 1)[1] for line in proc.stderr.decode(errors='replace').splitlines()
             if 'error:' in line]
    return {'returncode': proc.returncode, 'errors': len(lines),
            'nodiscardErrors': sum('nodiscard' in line.lower() for line in lines),
            'inlineVariableErrors': sum('inline variable' in line.lower() for line in lines),
            'optionalErrors': sum('optional' in line.lower() for line in lines)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--baseline', required=True, help='Git revision before annotation change')
    ap.add_argument('--clang', default='clang++')
    ap.add_argument('--gcc', default='g++')
    ap.add_argument('--output', required=True, help='new report file')
    args = ap.parse_args()
    output = Path(args.output)
    if output.exists():
        raise RuntimeError('report already exists')
    commit = checked(['git', 'rev-parse', '--verify', args.baseline + '^{commit}']).decode().strip()
    results = {'baselineCommit': commit, 'currentBaseSha256': hashlib.sha256(
        (ROOT / 'src/drw_base.h').read_bytes()).hexdigest(), 'compilers': {},
        'limits': ['full public headers and production library still require C++17',
                   'MSVC language reporting is simulated with _MSVC_LANG, not an MSVC build',
                   'preprocessed equivalence and selected warnings do not establish cross-platform ABI']}
    with tempfile.TemporaryDirectory(prefix='libdxfrw-nodiscard-') as tmp:
        tmp = Path(tmp)
        archive = tmp / 'baseline.tar'
        with archive.open('wb') as stream:
            proc = subprocess.run(['git', 'archive', '--format=tar', commit, 'src'], cwd=str(ROOT),
                                  stdout=stream, stderr=subprocess.PIPE, timeout=120)
        if proc.returncode:
            raise RuntimeError(proc.stderr.decode(errors='replace'))
        with tarfile.open(archive) as tf:
            # The archive is generated from the pinned local Git tree, not external input.
            tf.extractall(str(tmp))
        baseline = tmp / 'src'
        current = ROOT / 'src'
        base_text = (current / 'drw_base.h').read_text()
        match = re.search(r'(#if \(defined\(_MSVC_LANG\).*?\n#endif)', base_text, re.S)
        if not match:
            raise RuntimeError('public annotation conditional is missing')
        snippet = (match.group(1) + '\nLIBDXFRW_NODISCARD int value() { return 1; }\n'
                   'int main() { return value() != 1; }\n').encode()
        ignored = b'#include <libdxfrw.h>\nvoid probe(dxfRW& r, DRW_Interface* i) { r.read(i, false); }\n'
        for compiler, family in ((args.clang, 'clang'), (args.gcc, 'gcc')):
            row = {'version': checked([compiler, '--version']).decode(errors='replace').splitlines()[0]}
            exe = tmp / (family + '-macro')
            checked([compiler, '-std=c++14', '-Wall', '-Wextra', '-Werror', '-pedantic-errors',
                     '-x', 'c++', '-', '-o', str(exe)], source=snippet)
            checked([str(exe)])
            row['strictCxx14AnnotationCompile'] = 'PASS'
            per_header = {}
            for header in HEADERS:
                source = ('#include <{}>\n'.format(header)).encode()
                a = checked([compiler, '-std=c++17', '-E', '-P', '-x', 'c++', '-', '-I', str(baseline)], source=source)
                b = checked([compiler, '-std=c++17', '-E', '-P', '-x', 'c++', '-', '-I', str(current)], source=source)
                if a != b:
                    raise RuntimeError(family + ' C++17 preprocessed output changed: ' + header)
                per_header[header] = hashlib.sha256(b).hexdigest()
            row['cxx17PreprocessedHeaderSha256'] = per_header
            for label, include in (('before', baseline), ('after', current)):
                proc = run([compiler, '-std=c++17', '-Wall', '-Wextra', '-Werror=unused-result',
                            '-pedantic-errors', '-x', 'c++', '-', '-I', str(include), '-fsyntax-only'], source=ignored)
                err = proc.stderr.decode(errors='replace')
                if not proc.returncode or not re.search(r'error:.*ignoring return value', err):
                    raise RuntimeError(family + ' ignored-result warning not enforced ' + label)
            row['cxx17IgnoredResultDiagnostic'] = 'PASS before and after'
            cxx14 = {}
            extra = '-ferror-limit=0' if family == 'clang' else '-fmax-errors=0'
            for label, include in (('before', baseline), ('after', current)):
                proc = run([compiler, '-std=c++14', '-Wall', '-Wextra', '-Werror', '-pedantic-errors',
                            extra, '-I', str(include), '-fsyntax-only', str(ADAPTER)])
                cxx14[label] = errors(proc)
            if cxx14['after']['nodiscardErrors'] != 0:
                raise RuntimeError(family + ' still reports nodiscard C++14 errors')
            if cxx14['before']['errors'] - cxx14['after']['errors'] != cxx14['before']['nodiscardErrors']:
                raise RuntimeError(family + ' unrelated adapter diagnostics changed')
            row['cxx14Adapter'] = cxx14
            results['compilers'][family] = row
        for version, defines, expected in (('c++14', [], ''), ('c++17', [], '[[nodiscard]]'),
                                           ('c++14', ['-D_MSVC_LANG=201703L'], '[[nodiscard]]')):
            raw = checked([args.clang, '-std=' + version, *defines, '-E', '-dM', '-I', str(current), str(ADAPTER)]).decode()
            line = next((line for line in raw.splitlines() if line.startswith('#define LIBDXFRW_NODISCARD')), None)
            if line is None or line[len('#define LIBDXFRW_NODISCARD'):].strip() != expected:
                raise RuntimeError('incorrect annotation expansion in ' + version + ' ' + repr(defines))
        results['languageMacro'] = 'PASS C++14 empty, C++17 attribute, simulated _MSVC_LANG attribute'
    output.write_text(json.dumps(results, indent=2) + '\n')
    print('PASS: strict annotation, C++17 header equivalence and diagnostics, C++14 adapter comparison')


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print('FAIL:', exc, file=sys.stderr)
        sys.exit(1)
