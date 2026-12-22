#!/usr/bin/env python3
"""Check the generated AC1015 compound links with independent LibreDWG."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="dwg-compound-links-") as directory:
        drawing = Path(directory) / "compound.dwg"
        decoded = Path(directory) / "compound.json"
        subprocess.run([args.probe, "--witness", str(drawing)], check=True)
        subprocess.run([args.dwgread, "-O", "JSON", "-o", str(decoded), str(drawing)],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        objects = json.loads(decoded.read_text())["OBJECTS"]
        selected = {o["handle"][-1]: o for o in objects
                    if isinstance(o.get("handle"), list)
                    and o["handle"][-1] in range(0x100, 0x105)}
        assert len(selected) == 5
        poly, first, last, end, other = (selected[h] for h in range(0x100, 0x105))
        assert [o.get("entity", o.get("object")) for o in
                (poly, first, last, end, other)] == [
                    "POLYLINE_2D", "VERTEX_2D", "VERTEX_2D", "SEQEND", "DICTIONARY"]

        def target(obj, field):
            return obj[field][-1] if obj[field][1] else 0

        assert target(poly, "first_vertex") == 0x101
        assert target(poly, "last_vertex") == 0x102
        assert target(poly, "seqend") == 0x103
        assert all(target(obj, "ownerhandle") == 0x100 for obj in (first, last, end))
        assert target(poly, "prev_entity") == target(poly, "next_entity") == 0
        assert target(first, "prev_entity") == target(last, "next_entity") == 0
        assert target(first, "next_entity") == 0x102
        assert target(last, "prev_entity") == 0x101
        assert target(end, "prev_entity") == target(end, "next_entity") == 0
        assert first["point"] == [1, 2, 0] and last["point"] == [3, 4, 0]
    print("AC1015 independent compound links PASS")


if __name__ == "__main__":
    main()
