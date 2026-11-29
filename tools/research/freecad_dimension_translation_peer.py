#!/usr/bin/env python3
"""Compare a generated translation-only block DIMENSION with ezdxf and FreeCAD.

Requires ezdxf in this interpreter and a separately built FreeCADCmd candidate.
DXF inputs and configuration are temporary. This checks selected property values,
not rendering, dimension evaluation, or broad producer interoperability.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile
import textwrap

import ezdxf


RUNNER = r'''
import FreeCAD as App, Import, json, os
source = os.environ["DIMENSION_PEER_SOURCE"]
for mode in (2, 3):
    doc = App.newDocument("DimensionPeer")
    option = "User parameter:BaseApp/Preferences/Mod/Import/DimensionPeer"
    params = App.ParamGet(option)
    params.SetInt("DxfImportMode", mode)
    params.SetBool("dxftext", True)
    params.SetBool("dxfUseDraftVisGroups", False)
    stats = Import.readDXF(source, doc.Name, True, option)
    dimensions = []
    for obj in doc.Objects:
        if obj.Name.startswith("Dimension"):
            values = {key: [getattr(obj, key).x, getattr(obj, key).y, getattr(obj, key).z]
                      for key in ("Start", "End", "Dimline")}
            values["Angle"] = obj.DxfRotation.Value
            dimensions.append(values)
    print("DIMENSION_PEER_RESULT=" + json.dumps({"mode": mode, "dimensions": dimensions,
          "unsupported": stats["unsupportedFeatures"], "importModule": Import.__file__}), flush=True)
    App.closeDocument(doc.Name)
'''


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--freecadcmd", required=True, type=Path)
    parser.add_argument("--insert-rotation", type=float, default=0.0, help="planar INSERT rotation in degrees")
    args = parser.parse_args()
    if not math.isfinite(args.insert_rotation):
        parser.error("INSERT rotation must be finite")
    command = args.freecadcmd.resolve(strict=True)
    if not command.is_file():
        raise ValueError("FreeCADCmd must be a file")
    with tempfile.TemporaryDirectory(prefix="freecad-dimension-peer-") as tmp:
        root = Path(tmp)
        source = root / "source.dxf"
        doc = ezdxf.new("R2007")
        doc.units = 4
        block = doc.blocks.new("DIM_B", base_point=(4, 5))
        block.add_linear_dim(base=(1, 2), p1=(0, 0), p2=(3, 0), angle=30).render()
        model = doc.modelspace()
        for point in ((10, 20), (30, 40)):
            model.add_blockref("DIM_B", point, dxfattribs={"rotation": args.insert_rotation})
        doc.saveas(source)
        audit = doc.audit()
        if audit.errors or audit.fixes:
            raise RuntimeError("ezdxf audit changed or rejected the generated source")
        expected = []
        for insert in model.query("INSERT"):
            entities = list(insert.virtual_entities())
            if len(entities) != 1 or entities[0].dxftype() != "DIMENSION":
                raise RuntimeError("unexpected ezdxf virtual entity inventory")
            dim = entities[0]
            expected.append({"Start": list(dim.dxf.defpoint2), "End": list(dim.dxf.defpoint3),
                             "Dimline": list(dim.dxf.defpoint), "Angle": dim.dxf.angle})
        expected.sort(key=lambda value: value["Start"])
        script = root / "probe.py"
        script.write_text(textwrap.dedent(RUNNER), encoding="utf-8")
        env = os.environ.copy()
        env["DIMENSION_PEER_SOURCE"] = str(source)
        proc = subprocess.run([str(command), "--user-cfg", str(root / "user.cfg"),
                               "--system-cfg", str(root / "system.cfg"), str(script)],
                              env=env, cwd=root, text=True, capture_output=True, timeout=120)
        marker = "DIMENSION_PEER_RESULT="
        results = [json.loads(line.split(marker, 1)[1]) for line in proc.stdout.splitlines() if marker in line]
        if proc.returncode or len(results) != 2 or {r["mode"] for r in results} != {2, 3}:
            raise RuntimeError("FreeCAD did not return both expected results: " + proc.stderr[-4000:])
        for result in results:
            actual = sorted(result["dimensions"], key=lambda value: value["Start"])
            if result["unsupported"] or len(actual) != len(expected):
                raise RuntimeError("FreeCAD did not retain the selected dimension inventory")
            for left, right in zip(actual, expected):
                if not math.isclose(left["Angle"], right["Angle"], abs_tol=1e-9, rel_tol=0):
                    raise RuntimeError("FreeCAD and ezdxf dimension angles differ")
                for field in ("Start", "End", "Dimline"):
                    if len(left[field]) != 3 or any(not math.isclose(a, b, abs_tol=1e-9, rel_tol=0)
                                                     for a, b in zip(left[field], right[field])):
                        raise RuntimeError("FreeCAD and ezdxf dimension coordinates differ")
        print(json.dumps({"ok": True, "ezdxfVersion": ezdxf.__version__, "sourceSha256": sha256(source),
                          "freecadcmdSha256": sha256(command), "importModuleSha256": sha256(results[0]["importModule"]),
                          "modes": [2, 3], "insertRotationDegrees": args.insert_rotation,
                          "dimensions": expected, "auditErrors": 0, "auditFixes": 0},
                         indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
