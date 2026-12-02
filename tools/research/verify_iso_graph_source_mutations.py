#!/usr/bin/env python3
"""Exercise the ISO source bit walker with mutated trace copies, not DWGs."""
import argparse
import contextlib
import hashlib
import importlib.util
import io
import json
import re
import sys
import tempfile
from pathlib import Path

if not __debug__:
    raise SystemExit("Run without Python optimization; checks require assertions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "trace", "peer-json"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location("iso_graph", Path(__file__).with_name("verify_iso_graph_source.py"))
    verifier = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(verifier)
    text = args.trace.read_text(errors="replace")
    rows = list(re.finditer(r"(ISO-GRAPH-FRAME handle=([0-9a-f]+) offset=\d+ size=\d+ handles=\d+ data=)([0-9a-f]+)", text))
    assert len(rows) == 13
    by_handle = {int(match.group(2), 16): match for match in rows}
    original = dict(verifier.FRAMES)
    original_argv = sys.argv[:]
    def run(trace_path, peer_path):
        sys.argv = [str(spec.origin), "--source", str(args.source), "--trace", str(trace_path), "--peer-json", str(peer_path)]
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                verifier.main()
            return True
        except (AssertionError, ValueError, UnicodeError, IndexError):
            return False
        finally:
            sys.argv = original_argv[:]
    with tempfile.TemporaryDirectory(prefix="iso-graph-controls-") as directory:
        root = Path(directory)
        for name, handle, bit in (("plot owner role", 6, 190), ("plot target", 6, 245),
                                  ("duplicate dictionary member target 82 to 83", 0x56, 481),
                                  ("material color body", 0x83, 39),
                                  ("extension XRECORD value", 0x103, 80),
                                  ("dictionary string", 6, 77)):
            match = by_handle[handle]
            raw = bytearray.fromhex(match.group(3))
            raw[bit // 8] ^= 0x80 >> (bit % 8)
            mutated = text[:match.start(3)] + raw.hex() + text[match.end(3):]
            path = root / (name.replace(" ", "-") + ".log")
            path.write_text(mutated)
            # Permit this exact byte change past the fixture fingerprint so
            # the independent semantic walker itself must reject it.
            meta = original[handle]
            verifier.FRAMES[handle] = (*meta[:3], hashlib.sha256(raw).hexdigest())
            assert not run(path, args.peer_json), name
            verifier.FRAMES[handle] = meta
            print("PASS: rejected", name)
        duplicate = root / "duplicate.log"
        duplicate.write_text(text + "\n" + by_handle[6].group(0) + "\n")
        assert not run(duplicate, args.peer_json)
        print("PASS: rejected duplicate frame")
        truncated = root / "truncated.log"
        match = by_handle[6]
        truncated.write_text(text[:match.start(3)] + match.group(3)[:-2] + text[match.end(3):])
        assert not run(truncated, args.peer_json)
        print("PASS: rejected truncated frame")
        altered_peer = json.loads(args.peer_json.read_text())
        material = next(item for item in altered_peer["OBJECTS"] if item.get("handle", [0,0,0])[2] == 0x83)
        material["opacity_percent"] = 0.0
        peer_path = root / "peer.json"
        peer_path.write_text(json.dumps(altered_peer))
        assert not run(args.trace, peer_path)
        print("PASS: rejected changed peer material value")
        duplicate_peer = json.loads(args.peer_json.read_text())
        duplicate_peer["OBJECTS"].append(duplicate_peer["OBJECTS"][0])
        peer_path.write_text(json.dumps(duplicate_peer))
        assert not run(args.trace, peer_path)
        print("PASS: rejected duplicate peer object")
        assert run(args.trace, args.peer_json)
        print("PASS: unchanged source evidence retry")


if __name__ == "__main__":
    main()
