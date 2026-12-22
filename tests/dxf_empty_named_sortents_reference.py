#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the empty named-block SORTENTSTABLE graph with ezdxf."""
from pathlib import Path
import subprocess
import sys
import tempfile

import ezdxf


def main() -> None:
    if ezdxf.__version__ != "1.4.4" or len(sys.argv) != 2:
        raise SystemExit("requires ezdxf 1.4.4 and the SORTENTSTABLE test executable")
    with tempfile.TemporaryDirectory(prefix="sortents-ezdxf-") as directory:
        subprocess.run([sys.argv[1], "--emit", directory], check=True, timeout=20)
        for version in ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
            for encoding in ("ascii", "binary"):
                path = Path(directory) / f"{version}-{encoding}.dxf"
                doc = ezdxf.readfile(path)
                block = doc.blocks["Named"].block_record
                dictionary = block.get_extension_dict().dictionary
                table = dictionary["ACAD_SORTENTS"]
                extra = dictionary["OTHER"]
                if (doc.dxfversion != version or dictionary.dxf.owner != block.dxf.handle
                        or table.dxftype() != "SORTENTSTABLE"
                        or table.dxf.owner != dictionary.dxf.handle
                        or table.dxf.block_record_handle != block.dxf.handle or list(table)
                        or extra.dxftype() != "XRECORD"
                        or extra.dxf.owner != dictionary.dxf.handle):
                    raise AssertionError(f"invalid named-block graph in {path.name}")
                auditor = doc.audit()
                if auditor.errors or auditor.fixes:
                    raise AssertionError(f"ezdxf repaired {path.name}")


if __name__ == "__main__":
    main()
