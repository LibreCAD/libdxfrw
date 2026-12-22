#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the public AC1014 SPATIAL_INDEX witness against physical DWG bits.

The source is the attachment to LibreDWG issue 1615. ODA §20.4.95 leaves
the tree opaque. The first leaf interpretation is provisional and follows
the independent, unmerged LibreDWG PR 1616 investigation.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

SHA = "dffa13e6853d5c4c570619ccac0919638ecb1ee7fee0977edcc3747bee3134d7"
URL = "https://github.com/user-attachments/files/35679553/SPATIAL_INDEX.dwg.gz"
TREE_SHA = "c26d7d2dfbc49faa9a76ed9d76f5fb0469422eace80f9305f59b5665b7269cd0"


class Bits:
    def __init__(self, data, pos=0):
        self.data, self.pos = data, pos

    def read(self, n):
        if n < 0 or self.pos + n > len(self.data) * 8:
            raise ValueError("bit range outside input")
        result = 0
        for i in range(self.pos, self.pos + n):
            result = (result << 1) | ((self.data[i // 8] >> (7 - i % 8)) & 1)
        self.pos += n
        return result

    def raw(self, n):
        return bytes(self.read(8) for _ in range(n))

    def short(self):
        tag = self.read(2)
        if tag == 0:
            return int.from_bytes(self.raw(2), "little")
        return self.read(8) if tag == 1 else 0 if tag == 2 else 256

    def long(self):
        tag = self.read(2)
        if tag == 0:
            return int.from_bytes(self.raw(4), "little")
        if tag == 1:
            return self.read(8)
        if tag == 2:
            return 0
        raise ValueError("invalid BL")

    def double(self):
        tag = self.read(2)
        if tag == 0:
            return struct.unpack("<d", self.raw(8))[0]
        if tag == 1:
            return 1.0
        if tag == 2:
            return 0.0
        raise ValueError("invalid BD")

    def handle(self, base):
        code, size = self.read(4), self.read(4)
        value = int.from_bytes(self.raw(size), "big")
        if code == 6:
            return base + 1
        if code == 8:
            return base - 1
        if code == 10:
            return base + value
        if code == 12:
            return base - value
        if code not in (0, 2, 3, 4, 5):
            raise ValueError("unsupported handle code")
        return value


def crc16(data):
    crc = 0xC0C1
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def first_leaf(tree):
    # The first two nodes have no entries. The third is the first leaf.
    pos = 0
    nodes = []
    for _ in range(3):
        assert tree[pos] == 1
        flags = tree[pos + 1]
        bounds = struct.unpack_from("<6H", tree, pos + 2)
        count = int.from_bytes(tree[pos + 14:pos + 16], "little")
        nodes.append((flags, bounds, count))
        pos += 16
    assert [n[2] for n in nodes] == [0, 0, 3]
    section_size = int.from_bytes(tree[pos:pos + 2], "big")
    section = tree[pos + 2:pos + 2 + section_size]
    # The witness has single-byte UMC deltas and zero MC values.
    assert section_size == 8 and section[1:6:2] == b"\0\0\0"
    deltas = list(section[0:6:2])
    assert all(value < 128 for value in deltas)
    handles, current = [], 0
    for delta in deltas:
        current += delta
        handles.append(current)
    return {"flags": [n[0] for n in nodes], "bounds": list(nodes[2][1]),
            "entry_handle_deltas": deltas, "entry_handles": handles,
            "section_suffix": section[6:].hex()}


def provisional_tree(tree):
    # The public investigation's node framing fits this specimen. Keep this
    # parser deliberately restricted to its one-byte delta and zero-MC form.
    pos = 0
    nodes, handles = [], []

    def take(n):
        nonlocal pos
        if n < 0 or pos + n > len(tree):
            raise ValueError("truncated spatial tree")
        result = tree[pos:pos + n]
        pos += n
        return result

    def node(depth):
        nonlocal pos
        if depth > 64 or take(1) != b"\x01":
            raise ValueError("invalid spatial node")
        flags = take(1)[0]
        bounds = struct.unpack("<6H", take(12))
        count = int.from_bytes(take(2), "little")
        nodes.append((depth, flags, bounds, count))
        if count:
            while count:
                size = int.from_bytes(take(2), "big")
                section = take(size)
                if size != 2 * count + 2:
                    raise ValueError("unexpected spatial entry section")
                current = 0
                for i in range(count):
                    delta, unknown = section[2 * i:2 * i + 2]
                    if delta >= 128 or unknown != 0:
                        raise ValueError("unsupported spatial delta")
                    current += delta
                    handles.append(current)
                count = int.from_bytes(take(2), "little")
        while pos < len(tree) and tree[pos] == 1:
            node(depth + 1)
        if take(1) != b"\x02":
            raise ValueError("missing spatial node terminator")

    node(0)
    padding = take(len(tree) - pos)
    assert padding == b"\0"
    assert len(handles) == len(set(handles))
    return {"nodes": len(nodes), "max_depth": max(n[0] for n in nodes),
            "nodes_by_depth": {str(d): sum(n[0] == d for n in nodes)
                               for d in sorted({n[0] for n in nodes})},
            "entry_handles": handles, "padding_bytes": len(padding)}


def bit_equal(a, start, b, count):
    x, y = Bits(a, start), Bits(b)
    return all(x.read(1) == y.read(1) for _ in range(count))


def verify(source, probe, dwgread=None):
    data = source.read_bytes()
    assert hashlib.sha256(data).hexdigest() == SHA, "unexpected source hash"
    assert data[:6] == b"AC1014"
    offset, size = 3490, 772
    assert int.from_bytes(data[offset:offset + 2], "little") == size
    assert crc16(data[offset:offset + 2 + size]) == int.from_bytes(
        data[offset + 2 + size:offset + 4 + size], "little")
    start = (offset + 2) * 8
    r = Bits(data, start)
    assert r.short() == 501
    object_handle = r.handle(0)
    assert object_handle == 91 and r.short() == 0  # no EED
    body_end = start + int.from_bytes(r.raw(4), "little")
    reactor_count = r.long()
    assert reactor_count == 1
    body_start = r.pos
    timestamps = [r.long(), r.long()]
    bounds = [r.double() for _ in range(6)]
    tree = r.raw(r.long())
    assert len(tree) == 512 and hashlib.sha256(tree).hexdigest() == TREE_SHA
    unknown_flag = r.read(2)
    unknown = r.raw(r.read(8))
    assert r.pos == body_end and unknown_flag == 2 and len(unknown) == 182
    source_handles = [r.handle(object_handle) for _ in range(reactor_count + 2)]
    assert source_handles == [90, 90, 0]

    fields = subprocess.check_output([str(probe), str(source)], text=True).split()
    assert len(fields) == 8
    handle, owner, day, ms, reactors, ok, bit_count = map(int, fields[:7])
    encoded = bytes.fromhex(fields[7])
    assert (handle, owner, day, ms, reactors, ok) == (
        object_handle, source_handles[0], *timestamps, reactor_count, 1)
    # R14 handles are written inline. Compare the data bits exactly and
    # resolve the normalized handle encodings separately.
    data_bits = body_end - body_start
    assert bit_equal(data, body_start, encoded, data_bits)
    emitted = Bits(encoded, data_bits)
    assert [emitted.handle(handle) for _ in range(reactor_count + 2)] == source_handles
    assert emitted.pos == bit_count
    leaf = first_leaf(tree)
    tree_summary = provisional_tree(tree)
    assert tree_summary["entry_handles"] == list(range(78, 89))
    entities = None
    if dwgread:
        with tempfile.TemporaryDirectory(prefix="spatial-index-reference-") as temp:
            output = Path(temp) / "source.json"
            subprocess.run([str(dwgread), "-O", "JSON", "-o", str(output), str(source)],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            objects = json.loads(output.read_text())["OBJECTS"]
        by_handle = {obj["handle"][-1]: obj for obj in objects
                     if len(obj.get("handle", [])) >= 3}
        entities = []
        for handle in tree_summary["entry_handles"]:
            obj = by_handle[handle]
            assert obj.get("entity") == "POINT"
            entities.append({"handle": handle, "type": obj["entity"],
                             "position": [obj[axis] for axis in ("x", "y", "z")]})
        assert [e["position"] for e in entities] == [[i, i, i] for i in range(11)]
        assert {e["handle"][-1] for e in objects if e.get("entity") == "POINT"} == set(tree_summary["entry_handles"])
    return {"source_url": URL, "source_sha256": SHA, "version": "AC1014",
            "object_handle": handle, "owner": owner, "reactors": source_handles[1:-1],
            "extension_dictionary": source_handles[-1], "timestamps": timestamps,
            "bounds": bounds, "tree_bytes": len(tree), "tree_sha256": TREE_SHA,
            "first_leaf_provisional": leaf, "tree_provisional": tree_summary,
            "libredwg_leaf_entities": entities,
            "unknown_bytes": len(unknown),
            "body_bits_preserved": data_bits, "common_handles_preserved": True,
            "crc16": "7a92", "scope": "same-version opaque replay; generic tree semantics unqualified"}


def self_test():
    assert Bits(bytes.fromhex("8000")).handle(91) == 90
    assert Bits(bytes.fromhex("415a")).handle(91) == 90
    assert Bits(bytes.fromhex("c101")).handle(91) == 90
    assert crc16(b"") == 0xC0C1
    assert bit_equal(bytes.fromhex("a0"), 1, bytes.fromhex("40"), 3)
    node = b"\x01\x00" + bytes(12) + b"\x01\x00"
    leaf = node + bytes.fromhex("00044e00000000000200")
    assert provisional_tree(leaf)["entry_handles"] == [78]
    try:
        provisional_tree(leaf[:-2])
    except ValueError:
        pass
    else:
        raise AssertionError("truncated tree was accepted")
    try:
        Bits(b"").read(1)
    except ValueError:
        return
    raise AssertionError("truncation was accepted")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--source", type=Path)
    parser.add_argument("--probe", type=Path)
    parser.add_argument("--dwgread", type=Path, help="optional independent LibreDWG executable")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    if not args.source or not args.probe:
        parser.error("--source and --probe are required")
    print(json.dumps(verify(args.source, args.probe, args.dwgread), indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
