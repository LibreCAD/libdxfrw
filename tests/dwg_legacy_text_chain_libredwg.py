#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify the planned AC1015 text chain with GNU LibreDWG."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--writer", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="legacy-text-") as root:
        run = subprocess.run(
            [args.writer, "--keep"], check=True, capture_output=True, text=True,
            timeout=60, env=dict(os.environ, TMPDIR=root, TEMP=root, TMP=root))
        path, = Path(root).glob("libdxfrw-legacy-*/chain-text.dwg")
        assert "TEXT OUTPUT " in run.stdout
        result = subprocess.run(
            [args.dwgread, "-O", "JSON", str(path)], check=True,
            capture_output=True, timeout=30)
        objects = json.loads(result.stdout)["OBJECTS"]
    styles = {o["name"]: o["handle"][2] for o in objects if o.get("object") == "STYLE"}
    by_handle = {o["handle"][2]: o for o in objects if o.get("handle")}
    handles = [0x451, 0x130, 0x999]
    assert styles["CHAIN_STYLE"] != styles["STANDARD"]
    for i, (handle, kind) in enumerate(zip(handles, ("TEXT", "MTEXT", "LINE"))):
        obj = by_handle[handle]
        assert obj["entity"] == kind and obj["entmode"] == 2 and obj["nolinks"] == 0
        assert obj["prev_entity"][3] == (handles[i - 1] if i else 0)
        assert obj["next_entity"][3] == (handles[i + 1] if i + 1 < len(handles) else 0)
    assert by_handle[handles[0]]["text_value"] == "single"
    assert by_handle[handles[1]]["text"] == r"first\Psecond"
    for handle in handles[:2]:
        assert by_handle[handle]["style"][3] == styles["CHAIN_STYLE"]
    print("LibreDWG AC1015 text chain and style references PASS")


if __name__ == "__main__":
    main()
