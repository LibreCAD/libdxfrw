#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Read generated IDBUFFER files with the pinned independent DXF reader."""
from pathlib import Path
import subprocess
import sys
import tempfile

import ezdxf


def main() -> None:
    if ezdxf.__version__ != "1.4.4" or len(sys.argv) != 2:
        raise SystemExit("requires ezdxf 1.4.4 and the IDBUFFER test executable")
    versions = ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
    with tempfile.TemporaryDirectory(prefix="idbuffer-ezdxf-") as directory:
        root = Path(directory)
        subprocess.run([sys.argv[1], "--emit", directory], check=True, timeout=20)
        for index, version in enumerate(versions):
            for encoding in ("ascii", "binary"):
                path = root / f"{index}-{encoding}.dxf"
                document = ezdxf.readfile(path)
                records = [obj for obj in document.objects if obj.dxftype() == "IDBUFFER"]
                if (document.dxfversion != version or len(records) != 1
                        or records[0].dxf.handle != "700"
                        or records[0].dxf.owner != "1F0"
                        or list(records[0].handles) != ["1A1", "1B2", "1A1"]):
                    raise AssertionError(f"IDBUFFER mismatch: {path.name}")


if __name__ == "__main__":
    main()
