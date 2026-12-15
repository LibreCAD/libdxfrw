#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check generated LAYER_INDEX tags with the pinned independent DXF reader."""
from pathlib import Path
import subprocess
import sys
import tempfile

import ezdxf


def main() -> None:
    if ezdxf.__version__ != "1.4.4" or len(sys.argv) != 2:
        raise SystemExit("requires ezdxf 1.4.4 and the LAYER_INDEX test executable")
    versions = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
    expected = [
        (0, "LAYER_INDEX"), (5, "700"), (330, "F0"),
        (100, "AcDbIndex"), (40, 2450000.25), (100, "AcDbLayerIndex"),
        (8, "First"), (360, "A1"), (90, 17),
        (8, "Second"), (360, "B2"), (90, 29),
    ]
    with tempfile.TemporaryDirectory(prefix="layer-index-ezdxf-") as directory:
        subprocess.run([sys.argv[1], "--emit", directory], check=True, timeout=20)
        for index, version in enumerate(versions):
            for encoding in ("ascii", "binary"):
                path = Path(directory) / f"{index}-{encoding}.dxf"
                document = ezdxf.readfile(path)
                records = [obj for obj in document.objects if obj.dxftype() == "LAYER_INDEX"]
                if document.dxfversion != version or len(records) != 1:
                    raise AssertionError(f"LAYER_INDEX identity mismatch: {path.name}")
                # ezdxf stores this object as tags rather than a typed class.
                tags = [(tag.code, tag.value)
                        for subclass in records[0].xtags.subclasses for tag in subclass]
                if tags != expected:
                    raise AssertionError(f"LAYER_INDEX tag mismatch: {path.name}")


if __name__ == "__main__":
    main()
