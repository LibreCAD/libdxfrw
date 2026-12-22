#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Enforce the PR 106 adapter and test structure limits using the metrics scanner."""
import argparse
import sys

from generate_build_inventory import tracked
from metrics import CXX, DATA_RE, FILE_LIMIT, ROOT, functions


def violations(rows):
    """Rows contain (path, line count, [(start, span, header)])."""
    errors = []
    large = []
    for path, count, bodies in rows:
        if count > FILE_LIMIT:
            errors.append(f"{path}: {count} lines > {FILE_LIMIT}")
        for line, span, _ in bodies:
            if span >= 1000:
                errors.append(f"{path}:{line}: {span} lines >= 1000")
            if span >= 400:
                large.append((path, line, span))
    if len(large) > 30:
        errors.append(f"{len(large)} functions >= 400 lines > 30")
        errors.extend(f"{path}:{line}: {span} lines" for path, line, span in large)
    return errors


def self_test():
    body = lambda span: (1, span, "")
    valid = [("tests/a.cpp", 2500, [body(399)] + [body(400)] * 29),
             ("dwg2dxf/b.cpp", 2500, [body(999)])]
    if violations(valid):
        raise RuntimeError("valid boundary rejected")
    if not violations([("tests/a.cpp", 2501, [])]):
        raise RuntimeError("oversized file accepted")
    if not violations([("dwg2dxf/b.cpp", 1, [body(1000)])]):
        raise RuntimeError("oversized function accepted")
    if not violations([("tests/a.cpp", 1, [body(400)] * 30),
                       ("dwg2dxf/b.cpp", 1, [body(400)])]):
        raise RuntimeError("combined function limit ignored")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        print("adapter/test structure boundary controls passed")
        return 0
    rows = []
    files = tracked(ROOT)
    if files is None:
        files = (ROOT / "source-release-files.txt").read_text().splitlines()
    for path in files:
        if not path.startswith(("dwg2dxf/", "tests/")) or not path.endswith(CXX):
            continue
        if DATA_RE.search(path):
            continue
        text = (ROOT / path).read_text(errors="replace")
        count = text.count("\n") + int(bool(text) and not text.endswith("\n"))
        rows.append((path, count, list(functions(text))))
    errors = violations(rows)
    large = sum(span >= 400 for _, _, bodies in rows for _, span, _ in bodies)
    print(f"Checked {len(rows)} files; {large} functions >= 400 lines (limit 30)")
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
