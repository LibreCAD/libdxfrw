#!/usr/bin/env python3
"""Check a two-polyline native MLINE projection after a transform or copy.

Requires ezdxf. This is a bounded DXF readback, not native MLINE proof.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

import ezdxf


def perpendicular_axis(axis):
    x1, y1, x2, y2 = axis
    length = math.hypot(x2 - x1, y2 - y1)
    if not all(map(math.isfinite, axis)) or not math.isfinite(length) or length < 1e-9:
        raise ValueError("expected a finite nondegenerate mirror axis")
    nx, ny = -(y2 - y1) / length, (x2 - x1) / length
    shifted = [x1 + nx, y1 + ny, x2 + nx, y2 + ny]
    offset = nx * (shifted[0] - x1) + ny * (shifted[1] - y1)
    if not all(map(math.isfinite, shifted)) or not math.isfinite(offset) or offset == 0.0:
        raise ValueError("cannot represent a distinct negative-control axis")
    return shifted


def check(source, output, dx, keep_originals=True, angle=None, center=(0.0, 0.0), axis=None, scale=None,
          stretch=None, dy=0.0):
    if angle is None and axis is None and scale is None and stretch is None and (not math.isfinite(dx) or dx == 0.0):
        raise ValueError("expected a finite nonzero displacement")
    if angle is not None and (not math.isfinite(angle) or angle % 360.0 == 0.0
                              or not all(map(math.isfinite, center))):
        raise ValueError("expected a finite nonzero rotation and center")
    if axis is not None:
        perpendicular_axis(axis)
    if scale is not None and (not math.isfinite(scale) or scale <= 0.0 or scale == 1.0
                              or not all(map(math.isfinite, center))):
        raise ValueError("expected a finite positive non-unit scale and center")
    if stretch is not None and (not all(map(math.isfinite, (*stretch, dx, dy)))
                                or stretch[0] >= stretch[2] or stretch[1] >= stretch[3]
                                or (dx == 0.0 and dy == 0.0)):
        raise ValueError("expected a finite nonempty stretch window and displacement")

    def xy(value, changed, position=True):
        if not changed:
            return value[0], value[1]
        if stretch is not None:
            inside = position and stretch[0] <= value[0] <= stretch[2] and stretch[1] <= value[1] <= stretch[3]
            return value[0] + (dx if inside else 0.0), value[1] + (dy if inside else 0.0)
        if axis is not None:
            x1, y1, x2, y2 = axis
            ox, oy = (x1, y1) if position else (0.0, 0.0)
            vx, vy = x2 - x1, y2 - y1
            projection = ((value[0] - ox) * vx + (value[1] - oy) * vy) / (vx * vx + vy * vy)
            return 2 * (ox + projection * vx) - value[0], 2 * (oy + projection * vy) - value[1]
        if scale is not None:
            cx, cy = center if position else (0.0, 0.0)
            return cx + (value[0] - cx) * scale, cy + (value[1] - cy) * scale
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
        if stretch is not None and any(not (stretch[0] <= v[0] <= stretch[2]
                                                and stretch[1] <= v[1] <= stretch[3])
                                       for v in vertices) and any(v[4] != 0.0 for v in vertices):
            raise ValueError("partial stretch control requires straight polyline segments")
        for changed in ((False, True) if keep_originals else (True,)):
            candidates = []
            for index, item in enumerate(remaining):
                if item.dxftype() != "LWPOLYLINE":
                    continue
                other = list(item.get_points("xyseb"))
                if len(vertices) == len(other) and all(
                    all(abs(x - y) < 1e-9 for x, y in zip(xy(a, changed), b[:2]))
                    and all(abs(x * (scale if changed and scale is not None else 1.0) - y) < 1e-9
                            for x, y in zip(a[2:4], b[2:4]))
                    and abs(a[4] * (-1 if changed and axis is not None else 1) - b[4]) < 1e-9
                    for a, b in zip(vertices, other)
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
                if old.code == 1011 or ((angle is not None or axis is not None) and old.code in (1012, 1013)) \
                        or (scale is not None and old.code == 1012):
                    positions += old.code == 1011
                    expected = (*xy(old.value, changed, old.code == 1011), old.value[2])
                    if any(not math.isfinite(a) or not math.isfinite(b) or abs(a - b) >= 1e-9
                           for a, b in zip(expected, new.value)):
                        raise ValueError("XDATA world coordinates did not follow their polyline")
                elif scale is not None and changed and old.code in (1041, 1042):
                    if (not math.isfinite(old.value) or not math.isfinite(new.value)
                            or old.value < 0 or not math.isfinite(old.value * scale)
                            or abs(old.value * scale - new.value) >= 1e-9):
                        raise ValueError("XDATA scalar did not follow the uniform scale")
                elif old.value != new.value:
                    raise ValueError("non-position XDATA changed")
    if remaining or positions == 0:
        raise ValueError("unexpected output entity or no world-position evidence")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--dx", type=float, default=10.0)
    parser.add_argument("--dy", type=float, default=0.0)
    parser.add_argument("--move-only", action="store_true")
    transform = parser.add_mutually_exclusive_group()
    transform.add_argument("--rotate-degrees", type=float)
    transform.add_argument("--mirror-axis", type=float, nargs=4, metavar=("X1", "Y1", "X2", "Y2"))
    transform.add_argument("--scale-factor", type=float)
    transform.add_argument("--stretch-window", type=float, nargs=4, metavar=("X1", "Y1", "X2", "Y2"))
    parser.add_argument("--center", type=float, nargs=2, default=(0.0, 0.0))
    args = parser.parse_args()
    source, output = (ezdxf.readfile(path) for path in (args.source, args.output))
    for doc in (source, output):
        audit = doc.audit()
        if audit.errors or audit.fixes:
            raise ValueError("independent DXF audit was not clean")
    check(source, output, args.dx, not args.move_only, args.rotate_degrees, args.center, args.mirror_axis,
          args.scale_factor, args.stretch_window, args.dy)
    # A wrong expected transform must fail, then unchanged input must pass.
    try:
        wrong_angle = None if args.rotate_degrees is None else args.rotate_degrees + 1.0
        if wrong_angle is not None and wrong_angle % 360.0 == 0.0:
            wrong_angle += 1.0
        wrong_axis = None if args.mirror_axis is None else perpendicular_axis(args.mirror_axis)
        wrong_scale = None if args.scale_factor is None else next(
            value for value in (2.0, 3.0, 0.5) if value != args.scale_factor)
        wrong_dx = next(value for value in (1.0, 2.0, 3.0) if value != args.dx)
        check(source, output, wrong_dx, not args.move_only,
              wrong_angle, args.center, wrong_axis, wrong_scale, args.stretch_window, args.dy)
    except ValueError:
        pass
    else:
        raise ValueError("wrong-transform control was accepted")
    check(source, output, args.dx, not args.move_only, args.rotate_degrees, args.center, args.mirror_axis,
          args.scale_factor, args.stretch_window, args.dy)
    print(json.dumps({"ok": True, "ezdxf": ezdxf.__version__, "dx": args.dx,
                      "sourceSha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
                      "outputSha256": hashlib.sha256(args.output.read_bytes()).hexdigest(),
                      "mode": ("stretch" if args.stretch_window is not None else "scale" if args.scale_factor is not None else "mirror" if args.mirror_axis is not None else
                               "rotate" if args.rotate_degrees is not None else "move")
                              + ("" if args.move_only else "-copy"),
                      "rotateDegrees": args.rotate_degrees, "center": args.center, "mirrorAxis": args.mirror_axis,
                      "scaleFactor": args.scale_factor,
                      "stretchWindow": args.stretch_window, "dy": args.dy,
                      "negativeAndRetry": "passed"}, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
