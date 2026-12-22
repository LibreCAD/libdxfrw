#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare a pinned AC1032 spatial-index frame with typed opaque replay.

The frame is extracted independently using the pinned LibreDWG instrumentation
in tools/research. This control does not establish full AC1032 file support.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from dwg_spatial_index_reference import Bits

FRAME_SHA = "4e4a649366743e41e4eeb9c7c6e458e7e461a5e23ced5696e697d81fead8056f"
SOURCE_SHA = "dc196e99b8944d169493c9f3205d45f8a579c0c96e81dbc7fc2f90cd971f7a7e"
SOURCE = "https://raw.githubusercontent.com/DomCR/ACadSharp/cde4339bffae054d426d0ed0479acb798572a4cd/samples/aec_objects/AecObjects.dwg"


def verify(frame, probe):
    raw = frame.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == FRAME_SHA
    source = Bits(raw)
    assert source.read(2) == 2
    assert int.from_bytes(source.raw(2), "little") == 775
    assert source.handle(0) == 3559
    assert source.short() == 0  # no EED
    assert source.long() == 1
    assert source.read(1) == 1  # no extension dictionary
    assert source.read(1) == 0  # no data store
    timestamps = [source.long(), source.long()]
    tail_start = source.pos
    bounds = [source.double() for _ in range(6)]
    tree = source.raw(source.long())
    assert source.long() == 0  # no member handles
    binary = source.raw(source.read(8))
    assert source.pos == 2044 and source.read(1) == 0  # no strings
    assert [source.handle(3559) for _ in range(2)] == [3558, 3558]
    assert source.pos == 2077
    assert timestamps == [2461078, 28713000]
    assert bounds == [2310364.3117888006, -1020.5000085234664,
                      321195.89401691506, 20471.099938690662, 1e10, 0.0]
    assert len(tree) == 89 and len(binary) == 107
    output = json.loads(subprocess.check_output([str(probe), str(frame)], text=True))
    assert (output["handle"], output["parent"], output["reactors"],
            output["timestamps"]) == (3559, 3558, [3558], timestamps)
    body = Bits(bytes.fromhex(output["body_hex"]))
    assert [body.long(), body.long()] == timestamps
    assert output["body_bits"] == body.pos + 2044 - tail_start
    source.pos = tail_start
    assert all(source.read(1) == body.read(1) for _ in range(2044 - tail_start))
    handles = Bits(bytes.fromhex(output["handles_hex"]))
    assert [handles.handle(3559) for _ in range(2)] == [3558, 3558]
    assert handles.pos == output["handle_bits"]
    return {"source_url": SOURCE, "source_sha256": SOURCE_SHA,
            "frame_sha256": FRAME_SHA, "version": "AC1032",
            "object_type": 775, "handle": 3559, "owner": 3558,
            "timestamps": timestamps, "bounds": bounds,
            "tree_bytes": len(tree), "tree_sha256": hashlib.sha256(tree).hexdigest(),
            "binary_bytes": len(binary), "binary_sha256": hashlib.sha256(binary).hexdigest(),
            "opaque_bits_replayed": 2044 - tail_start,
            "scope": "bounded frame decode and same-version opaque replay; full AC1032 read and tree semantics unqualified"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--frame", type=Path, required=True)
    parser.add_argument("--probe", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(verify(args.frame, args.probe), indent=2))
