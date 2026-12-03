#!/usr/bin/env python3
"""Check the pinned ISO source EED frame and two independently decoded maps.

Inputs: original DWG, scratch CRC-checked frame trace, unmodified libdxfrw -d
trace, LibreDWG JSON, and LibreDWG verbose log. This verifies the captured body,
not the decompression algorithms or the provenance of the original drawing.
"""
import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

if not __debug__:
    raise SystemExit("Run without Python optimization; source checks require assertions")

EXPECTED_SHA256 = "b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "frame-trace", "map-trace", "peer-json", "peer-trace"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--output", action="append", default=[], type=Path,
                        help="diagnostic DXF output to check with ezdxf")
    parser.add_argument("--mutation-controls", action="store_true",
                        help="reject modified trace copies and retry original evidence")
    args = parser.parse_args()
    assert hashlib.sha256(args.source.read_bytes()).hexdigest() == EXPECTED_SHA256
    frame_lines = re.findall(
        r"ISO-EED-FRAME offset=(\d+) size=(\d+) handles=(\d+) data=([0-9a-f]+)",
        args.frame_trace.read_text(errors="replace"))
    assert len(frame_lines) == 1
    offset, size, handles, encoded = frame_lines[0]
    assert (int(offset), int(size), int(handles)) == (29229, 194, 32)
    body = bytes.fromhex(encoded)
    assert len(body) == int(size)
    bits = "".join(f"{byte:08b}" for byte in body)
    position = 0

    def take(count):
        nonlocal position
        value = int(bits[position:position + count], 2)
        position += count
        return value

    assert take(2) == 0 and take(8) == 77
    assert take(8) == 2 and take(16) == 0x2103
    assert position == 34 and take(2) == 1 and take(8) == 17
    assert position == 44 and take(8) == 0x52 and take(16) == 0x1FB
    assert position == 68
    payload = bytes(take(8) for _ in range(17))
    assert position == 204 and payload.hex() == "460100475800000005000000000000054b"
    assert take(2) == 2  # end of the EED application list
    source_map = [int(value, 16) for value in re.findall(
        r"object map lastHandle=\s*0x([0-9a-fA-F]+)", args.map_trace.read_text(errors="replace"))]
    peer_map = [int(value, 16) for value in re.findall(
        r"object_map\{([0-9a-fA-F]+)\}\s*=\s*\d+", args.peer_trace.read_text(errors="replace"))]
    for entries in (source_map, peer_map):
        assert len(entries) == 501 and len(set(entries)) == 501
        assert all(left < right for left, right in zip(entries, entries[1:]))
        assert 0x54B not in entries
        assert max(value for value in entries if value < 0x54B) == 0x279
        assert min(value for value in entries if value > 0x54B) == 0x930
    assert source_map == peer_map
    objects = json.loads(args.peer_json.read_text())["OBJECTS"]
    by_handle = {item["handle"][2]: item for item in objects if "handle" in item}
    assert len(by_handle) == 501 and 0x54B not in by_handle
    polyline = by_handle[0x2103]
    assert polyline["entity"] == "LWPOLYLINE"
    assert by_handle[0x1FB]["name"] == "AcDbBlockRepETag"
    assert polyline["eed"][0]["size"] == 17
    assert polyline["eed"][0]["handle"][-1] == 0x1FB
    assert [(entry["code"], entry["value"][-1] if entry["code"] == 5 else entry["value"])
            for entry in polyline["eed"]] == [(70, 1), (71, 88), (5, 0x54B)]
    print("PASS: source frame EED code 5 targets 0x54B, absent from both 501-entry maps")
    if args.mutation_controls:
        frame_text = args.frame_trace.read_text(errors="replace")
        map_text = args.map_trace.read_text(errors="replace")
        peer_text = args.peer_trace.read_text(errors="replace")
        frame_pattern = r"(ISO-EED-FRAME offset=\d+ size=\d+ handles=\d+ data=)([0-9a-f]+)"
        match = re.search(frame_pattern, frame_text)
        assert match
        encoded = match.group(2)
        changed = encoded.replace("460100475800000005000000000000054b",
                                  "460100475800000005000000000000054c", 1)
        assert changed != encoded
        bad_target = frame_text[:match.start(2)] + changed + frame_text[match.end(2):]
        short_frame = frame_text[:match.start(2)] + encoded[:-2] + frame_text[match.end(2):]
        bad_map = map_text.replace("object map lastHandle= 0x930 ",
                                   "object map lastHandle= 0x54b ", 1)
        bad_peer = peer_text.replace("object_map{930} = 118", "object_map{279} = 118", 1)
        assert bad_map != map_text and bad_peer != peer_text
        command = [sys.executable, str(Path(__file__).resolve()),
                   "--source", str(args.source), "--frame-trace", str(args.frame_trace),
                   "--map-trace", str(args.map_trace), "--peer-json", str(args.peer_json),
                   "--peer-trace", str(args.peer_trace)]
        with tempfile.TemporaryDirectory(prefix="iso-xdata-controls-") as directory:
            for name, flag, text in (("wrong target", "--frame-trace", bad_target),
                                     ("short frame", "--frame-trace", short_frame),
                                     ("changed source map", "--map-trace", bad_map),
                                     ("duplicate peer map", "--peer-trace", bad_peer)):
                path = Path(directory) / (name.replace(" ", "-") + ".log")
                path.write_text(text)
                mutant = command.copy()
                mutant[mutant.index(flag) + 1] = str(path)
                result = subprocess.run(mutant, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                        check=False)
                assert result.returncode != 0, name
                print(f"PASS: rejected {name}")
            assert subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                  check=False).returncode == 0
            print("PASS: unchanged evidence retry")
    if args.output:
        import ezdxf
        for path in args.output:
            document = ezdxf.readfile(path)
            hits = []
            for block in document.blocks:
                for entity in block:
                    if entity.dxftype() != "LWPOLYLINE":
                        continue
                    try:
                        tags = entity.get_xdata("AcDbBlockRepETag")
                    except ezdxf.DXFValueError:
                        continue
                    if (any(tag.code == 1071 and tag.value == 88 for tag in tags)
                        and any(tag.code == 1005 and tag.value.upper() == "54B" for tag in tags)):
                        hits.append(entity.dxf.handle)
            assert hits == ["23BF"] and document.entitydb.get("54B") is None
            print(f"PASS {path}: diagnostic output retains unresolved 1005 target 54B")


if __name__ == "__main__":
    main()
