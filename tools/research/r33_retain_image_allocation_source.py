#!/usr/bin/env python3
"""Create the selected IMAGE allocation test with only final cleanup omitted.

The source digest and exact replacement are checked so this scratch control
cannot silently drift from the tracked allocation test. No repository file is
modified. The generated program still runs all of the original failure/retry
assertions and retains the output directory for optional peer inspection.
"""
import argparse
import hashlib
from pathlib import Path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', required=True)
    parser.add_argument('--expected-source-sha256', required=True)
    parser.add_argument('--output', required=True)
    args = parser.parse_args()
    content = Path(args.source).read_bytes()
    if hashlib.sha256(content).hexdigest() != args.expected_source_sha256:
        raise SystemExit('allocation-test source hash mismatch')
    before = b'    std::filesystem::remove_all(directory, error);\n    return true;'
    after = b'    return true;'
    if content.count(before) != 1:
        raise SystemExit('cleanup anchor absent or ambiguous')
    generated = content.replace(before, after, 1)
    Path(args.output).write_bytes(generated)
    print(hashlib.sha256(generated).hexdigest())


if __name__ == '__main__':
    main()
