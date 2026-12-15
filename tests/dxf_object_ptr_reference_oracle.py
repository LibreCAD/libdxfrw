#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check OBJECT_PTR output with an independent DXF reader."""
from pathlib import Path
import subprocess
import sys
import tempfile

import ezdxf


def main() -> None:
    if ezdxf.__version__ != "1.4.4" or len(sys.argv) != 2:
        raise SystemExit("requires ezdxf 1.4.4 and the OBJECT_PTR test executable")
    versions = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
    with tempfile.TemporaryDirectory(prefix="object-ptr-ezdxf-") as directory:
        subprocess.run([sys.argv[1], "--emit", directory], check=True, timeout=30)
        for index, version in enumerate(versions):
            for encoding in ("ascii", "binary"):
                path = Path(directory) / f"{index}-{encoding}.dxf"
                doc = ezdxf.readfile(path)
                objects = [obj for obj in doc.objects if obj.dxftype() == "OBJECT_PTR"]
                classes = [cls for cls in doc.classes if cls.dxf.name == "OBJECT_PTR"]
                if doc.dxfversion != version or len(objects) != 1 or len(classes) != 1:
                    raise AssertionError(f"identity mismatch: {path.name}")
                obj, cls = objects[0], classes[0]
                appdata = [(tag.code, tag.value) for tag in obj.xtags.appdata[0]]
                if (obj.dxf.handle != "700" or obj.dxf.owner != "F0"
                    or obj.get_reactors() != ["A1", "B2"]
                    or appdata != [(102, "{ACAD_REACTORS"), (330, "A1"),
                                   (330, "B2"), (102, "}")]
                    or len(obj.xtags.subclasses) != 1
                    or cls.dxf.cpp_class_name != "CAseDLPNTableRecord"
                    or cls.dxf.app_name != '"ASE-LPNTableRecord"' or cls.dxf.flags != 1):
                    raise AssertionError(f"record mismatch: {path.name}")


if __name__ == "__main__":
    main()
