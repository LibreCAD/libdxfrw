#!/usr/bin/env python3
"""Check LibreDWG JSON for the generated R2000 named attribute style control."""
import json
import sys
from pathlib import Path


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: check_dwg_legacy_attribute_styles.py <dwgread-json>")
    objects = json.loads(Path(sys.argv[1]).read_text())["OBJECTS"]
    styles = [obj for obj in objects if obj.get("object") == "STYLE"
              and obj.get("name") == "ISO3098"]
    attributes = [obj for obj in objects if obj.get("entity") == "ATTRIB"
                  and obj.get("tag") in {"FIRST", "SECOND", "SINGLE"}]
    if len(styles) != 1 or len(attributes) != 3:
        raise SystemExit("expected one named STYLE and three ATTRIB records")
    target = styles[0]["handle"][-1]
    if ({obj["tag"] for obj in attributes} != {"FIRST", "SECOND", "SINGLE"}
            or any(obj.get("style", [None])[-1] != target for obj in attributes)):
        raise SystemExit("attribute STYLE references do not match ISO3098")
    print("LibreDWG readback matches all three named attribute styles")


if __name__ == "__main__":
    main()
