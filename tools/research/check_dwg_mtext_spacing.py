#!/usr/bin/env python3
"""Check the generated embedded MTEXT spacing with LibreDWG JSON readback."""
import json
import sys
from pathlib import Path


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_dwg_mtext_spacing.py <dwgread-json>")
    data = json.loads(Path(sys.argv[1]).read_text())
    records = [obj for obj in data["OBJECTS"]
               if obj.get("entity") == "ATTRIB" and obj.get("tag") in
               {"TAG0", "TAG1", "TAG2"}]
    expected = {f"TAG{i}": (f"embedded{i}", i, 1.25) for i in range(3)}
    actual = {obj["tag"]: (obj.get("text"), obj.get("linespace_style"),
                           obj.get("linespace_factor")) for obj in records}
    if len(records) != len(expected) or actual != expected:
        raise SystemExit(f"unexpected embedded MTEXT spacing: {actual!r}")
    print("LibreDWG readback matches all three embedded MTEXT spacing records")


if __name__ == "__main__":
    main()
