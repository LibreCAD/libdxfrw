#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exported-symbol guard for pure refactors (member functions keep their symbols).

    tools/symbol_check.py --lib BUILD/libdxfrw.a --update   # record
    tools/symbol_check.py --lib BUILD/libdxfrw.a --check    # exit 1 on any added/removed symbol

Symbols are the defined external text/data/weak entries of the archive,
demangled and sorted; the baseline is metrics/baseline-symbols.txt.gz.
"""
from __future__ import annotations

import argparse
import gzip
from pathlib import Path
import subprocess
import sys

BASELINE = Path(__file__).resolve().parents[1] / "metrics" / "baseline-symbols.txt.gz"


def symbols(lib: str) -> list[str]:
    nm = subprocess.run(["nm", "-g", "--defined-only", lib], capture_output=True, text=True, check=True)
    names = [line.split()[2] for line in nm.stdout.splitlines()
             if len(line.split()) == 3 and line.split()[1] in "TWDSBR"]
    out = subprocess.run(["c++filt"], input="\n".join(names), capture_output=True, text=True, check=True)
    return sorted(set(out.stdout.splitlines()))


def symbol_owner(name: str) -> str:
    # The demangler prints these before the fully qualified owning type.
    for label in ("typeinfo for ", "typeinfo name for ", "vtable for ",
                  "thread-local wrapper routine for "):
        if name.startswith(label):
            return name.removeprefix(label)
    return name


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--lib", required=True)
    ap.add_argument("--baseline", type=Path, default=BASELINE)
    ap.add_argument("--allow-prefix", action="append", default=[],
                    help="allow newly defined symbols starting with this prefix")
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--update", action="store_true")
    mode.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if a.allow_prefix and (a.update or "" in a.allow_prefix):
        ap.error("--allow-prefix requires --check and a nonempty prefix")
    now = symbols(a.lib)
    if a.update:
        a.baseline.parent.mkdir(parents=True, exist_ok=True)
        with gzip.open(a.baseline, "wt") as handle:
            handle.write("\n".join(now) + "\n")
        print(f"recorded {len(now)} symbols -> {a.baseline}")
        return 0
    with gzip.open(a.baseline, "rt") as handle:
        old = handle.read().splitlines()
    added, removed = sorted(set(now) - set(old)), sorted(set(old) - set(now))
    prefixes = tuple(a.allow_prefix)
    allowed = [name for name in added if symbol_owner(name).startswith(prefixes)]
    unexpected = sorted(set(added) - set(allowed))
    print(f"{len(now)} symbols; added {len(added)}, removed {len(removed)}"
          + (f"; allowed additions {len(allowed)}" if a.allow_prefix else ""))
    for sign, items in (("+", unexpected), ("-", removed), ("allowed +", allowed)):
        for item in items[:40]:
            print(f"  {sign} {item}")
    return 1 if unexpected or removed else 0


if __name__ == "__main__":
    sys.exit(main())
