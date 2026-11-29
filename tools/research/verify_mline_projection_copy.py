#!/usr/bin/env python3
"""Check a two-polyline native MLINE projection after a move or copy.

Requires ezdxf. This is a bounded DXF readback, not native MLINE proof.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

import ezdxf


def check(source, output, dx, keep_originals=True):
    if not math.isfinite(dx) or dx == 0.0:
        raise ValueError("expected a finite nonzero displacement")
    original = list(source.modelspace())
    remaining = list(output.modelspace())
    if source.dxfversion != "AC1032" or output.dxfversion != "AC1032":
        raise ValueError("expected DXF 2018 inputs")
    if len(original) != 2 or len(remaining) != (4 if keep_originals else 2):
        raise ValueError("unexpected polyline count")
    positions = 0
    for entity in original:
        if entity.dxftype() != "LWPOLYLINE":
            raise ValueError("unexpected source entity")
        vertices = list(entity.get_points("xyseb"))
        for shift in ((0.0, dx) if keep_originals else (dx,)):
            candidates = []
            for index, item in enumerate(remaining):
                if item.dxftype() != "LWPOLYLINE":
                    continue
                other = list(item.get_points("xyseb"))
                if len(vertices) == len(other) and all(
                    abs(a[0] + shift - b[0]) < 1e-9 and abs(a[1] - b[1]) < 1e-9
                    and a[2:] == b[2:] for a, b in zip(vertices, other)
                ):
                    candidates.append(index)
            if len(candidates) != 1:
                raise ValueError("missing or ambiguous translated polyline")
            target = remaining.pop(candidates[0])
            source_tags = entity.get_xdata("LibreCAD_MLINE")
            target_tags = target.get_xdata("LibreCAD_MLINE")
            if len(source_tags) != len(target_tags):
                raise ValueError("XDATA tag count changed")
            for old, new in zip(source_tags, target_tags):
                if old.code != new.code:
                    raise ValueError("XDATA tag code changed")
                if old.code == 1011:
                    positions += 1
                    if any(not math.isfinite(old.value[i]) or not math.isfinite(new.value[i])
                           or abs(old.value[i] + (shift if i == 0 else 0) - new.value[i]) >= 1e-9
                           for i in range(3)):
                        raise ValueError("XDATA world position did not follow its polyline")
                elif old.value != new.value:
                    raise ValueError("non-position XDATA changed")
    if remaining or positions == 0:
        raise ValueError("unexpected output entity or no world-position evidence")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--dx", type=float, default=10.0)
    parser.add_argument("--move-only", action="store_true")
    args = parser.parse_args()
    source, output = (ezdxf.readfile(path) for path in (args.source, args.output))
    for doc in (source, output):
        audit = doc.audit()
        if audit.errors or audit.fixes:
            raise ValueError("independent DXF audit was not clean")
    check(source, output, args.dx, not args.move_only)
    # A wrong expected displacement must fail, then unchanged input must pass.
    try:
        check(source, output, args.dx + 1.0, not args.move_only)
    except ValueError:
        pass
    else:
        raise ValueError("wrong-displacement control was accepted")
    check(source, output, args.dx, not args.move_only)
    print(json.dumps({"ok": True, "ezdxf": ezdxf.__version__, "dx": args.dx,
                      "sourceSha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
                      "outputSha256": hashlib.sha256(args.output.read_bytes()).hexdigest(),
                      "mode": "move" if args.move_only else "copy",
                      "negativeAndRetry": "passed"}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
