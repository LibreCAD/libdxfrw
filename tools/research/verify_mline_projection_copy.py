#!/usr/bin/env python3
"""Check a two-polyline native MLINE projection after a move, rotation or copy.

Requires ezdxf. This is a bounded DXF readback, not native MLINE proof.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

import ezdxf


def check(source, output, dx, keep_originals=True, angle=None, center=(0.0, 0.0)):
    if angle is None and (not math.isfinite(dx) or dx == 0.0):
        raise ValueError("expected a finite nonzero displacement")
    if angle is not None and (not math.isfinite(angle) or angle % 360.0 == 0.0
                              or not all(map(math.isfinite, center))):
        raise ValueError("expected a finite nonzero rotation and center")

    def xy(value, changed, position=True):
        if not changed:
            return value[0], value[1]
        if angle is None:
            return value[0] + (dx if position else 0.0), value[1]
        radians = math.radians(angle)
        cx, cy = center if position else (0.0, 0.0)
        x, y = value[0] - cx, value[1] - cy
        return (cx + x * math.cos(radians) - y * math.sin(radians),
                cy + x * math.sin(radians) + y * math.cos(radians))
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
        for changed in ((False, True) if keep_originals else (True,)):
            candidates = []
            for index, item in enumerate(remaining):
                if item.dxftype() != "LWPOLYLINE":
                    continue
                other = list(item.get_points("xyseb"))
                if len(vertices) == len(other) and all(
                    all(abs(x - y) < 1e-9 for x, y in zip(xy(a, changed), b[:2]))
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
                if old.code == 1011 or (angle is not None and old.code in (1012, 1013)):
                    positions += old.code == 1011
                    expected = (*xy(old.value, changed, old.code == 1011), old.value[2])
                    if any(not math.isfinite(a) or not math.isfinite(b) or abs(a - b) >= 1e-9
                           for a, b in zip(expected, new.value)):
                        raise ValueError("XDATA world coordinates did not follow their polyline")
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
    parser.add_argument("--rotate-degrees", type=float)
    parser.add_argument("--center", type=float, nargs=2, default=(0.0, 0.0))
    args = parser.parse_args()
    source, output = (ezdxf.readfile(path) for path in (args.source, args.output))
    for doc in (source, output):
        audit = doc.audit()
        if audit.errors or audit.fixes:
            raise ValueError("independent DXF audit was not clean")
    check(source, output, args.dx, not args.move_only, args.rotate_degrees, args.center)
    # A wrong expected transform must fail, then unchanged input must pass.
    try:
        wrong_angle = None if args.rotate_degrees is None else args.rotate_degrees + 1.0
        if wrong_angle is not None and wrong_angle % 360.0 == 0.0:
            wrong_angle += 1.0
        check(source, output, args.dx + 1.0, not args.move_only,
              wrong_angle, args.center)
    except ValueError:
        pass
    else:
        raise ValueError("wrong-transform control was accepted")
    check(source, output, args.dx, not args.move_only, args.rotate_degrees, args.center)
    print(json.dumps({"ok": True, "ezdxf": ezdxf.__version__, "dx": args.dx,
                      "sourceSha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
                      "outputSha256": hashlib.sha256(args.output.read_bytes()).hexdigest(),
                      "mode": ("rotate" if args.rotate_degrees is not None else "move")
                              + ("" if args.move_only else "-copy"),
                      "rotateDegrees": args.rotate_degrees, "center": args.center,
                      "negativeAndRetry": "passed"}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
