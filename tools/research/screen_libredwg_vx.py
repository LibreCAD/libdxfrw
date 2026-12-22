#!/usr/bin/env python3
"""Screen a pinned LibreDWG tree for custom VX and spatial-index witnesses.

Fetch the recursive tree with gh api repos/LibreDWG/libredwg/git/trees/$COMMIT?recursive=1.
Pass that JSON with --tree. Use --download to populate the local cache.
The receipt is a name screen, not proof of physical layout or producer fidelity.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import urllib.parse
import urllib.request

COMMIT = "958072b601fdce976b7714818582c5696c3198d2"
BASE = "https://raw.githubusercontent.com/LibreDWG/libredwg/" + COMMIT + "/"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tree", type=Path, required=True)
    parser.add_argument("--cache", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--download", action="store_true")
    args = parser.parse_args()
    tree = json.loads(args.tree.read_text())
    if tree.get("truncated"):
        raise SystemExit("refusing truncated tree")
    args.cache.mkdir(parents=True, exist_ok=True)
    samples = []
    for item in sorted(tree["tree"], key=lambda entry: entry["path"]):
        path = item["path"]
        if not path.lower().endswith(".dwg") or not 0 < item.get("size", 0) < 1_000_000:
            continue
        cached = args.cache / (hashlib.sha256(path.encode()).hexdigest()[:16] + ".dwg")
        if not cached.exists() and args.download:
            with urllib.request.urlopen(BASE + urllib.parse.quote(path), timeout=35) as response:
                cached.write_bytes(response.read())
        raw = cached.read_bytes()
        # Check the Git blob identity as well as recording a portable SHA-256.
        blob = hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest()
        if blob != item["sha"]:
            raise SystemExit("Git blob mismatch: " + path)
        result = subprocess.run(["dwgread", "-O", "minJSON", str(cached)],
                                capture_output=True, timeout=45, check=True)
        data = json.loads(result.stdout)
        objects = data.get("OBJECTS", [])
        if not objects:
            raise SystemExit("no parsed objects: " + path)
        classes = data.get("CLASSES", [])
        vx_classes = sum("vxtablerecord" in str(c).lower()
                         or "vx_control" in str(c).lower() for c in classes)
        vx_records = sum("vxtablerecord" in str(o.get("object", "")).lower()
                         or "vxtablerecord" in str(o.get("dxfname", "")).lower()
                         for o in objects)
        spatial = sum("spatial_index" in str(o.get("object", "")).lower()
                      for o in objects)
        samples.append({"path": path, "sha256": hashlib.sha256(raw).hexdigest(),
                        "version": raw[:6].decode("ascii", "replace"),
                        "vx_classes": vx_classes, "vx_records": vx_records,
                        "spatial_records": spatial})
    receipt = {"scope": "Name screening only, files under 1 MB; no physical or producer qualification",
               "commit": COMMIT, "reader": "LibreDWG 0.15 minJSON",
               "samples": samples}
    args.output.write_text(json.dumps(receipt, indent=2) + "\n")
    print("Screened", len(samples), "DWGs")


if __name__ == "__main__":
    main()
