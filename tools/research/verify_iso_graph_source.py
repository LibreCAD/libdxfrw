#!/usr/bin/env python3
"""Independently walk selected ISO DWG source-frame bits against LibreDWG JSON.

The trace must come from one source read using the accompanying print-only
instrumentation. This is source evidence, not an output-admission check.
"""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

if not __debug__:
    raise SystemExit("Run without Python optimization; checks require assertions")

SOURCE_SHA = "b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2"
FRAMES = {
    0x10: (142, 12, 54, "c16217c443cd107578ce141793069aae6d41dc8b43fe0f55507f11fa453f656e"),
    0x04: (45041, 30, 102, "1e3f61f441a30d7de3860d6c43b39eb91976eb34fa5406d3a8624fab7b61cae3"),
    0x05: (46240, 8, 24, "b0726b7c2a0e1830d5286e2eb2ffa2521fd5c47ff4a07071a4e8a84507b17d5d"),
    0x06: (890, 31, 58, "1964cac0a21c50d16d9b2c1c38192686aa8ba424132201d649ed41c1fd7347db"),
    0x07: (422, 406, 204, "e64183544db801dfee23adc0a6044bde0f4ef4ea550aec61f30f1d1ee0a772d7"),
    0x56: (46042, 65, 86, "46a8b568ff6b44c00b308816ed537e2ad86d2c1b1ecb5768b8b286721dfdac32"),
    0x81: (49717, 93, 38, "ecac833d7b6a5edb830ee72cb13f42e5e47053321c4d688d96984870f25d00f9"),
    0x82: (49619, 93, 38, "6f8a9867b979cce7c0e1cfb10df401a4daf9856ad8443b9c16f00ac18002f61d"),
    0x83: (49815, 91, 38, "c70bfd06fceeedc45c556023a5f20147a90346fc0a53aa9762bd76ca44644adc"),
    0x102: (48943, 69, 42, "21603becf8275c3e7ac612cb05fb83e3412b47770e3b7212ab778798328ed03a"),
    0x103: (50341, 16, 36, "0e2b9dc7206dd20d457d3ef1c58672b47ba7bc7e09ee6b5f5cead3aed829c20a"),
    0x107: (44987, 49, 42, "badd9aef84b884481abb27edb6e3f1a8c2c031f992ee3e1356c106cf6aab2031"),
    0x108: (48925, 13, 36, "e0625ba18f9fc1da16d6d0714a56ded81dee2f9a7d136c597a6ca1edb63eab2b"),
}


class Bits:
    def __init__(self, data, start=0, end=None):
        self.bits = "".join(f"{byte:08b}" for byte in data)
        self.pos = start
        self.end = len(self.bits) if end is None else end
        assert 0 <= self.pos <= self.end <= len(self.bits)

    def take(self, count):
        assert count >= 0 and self.pos + count <= self.end
        value = int(self.bits[self.pos:self.pos + count], 2) if count else 0
        self.pos += count
        return value

    def raw(self, count):
        return bytes(self.take(8) for _ in range(count))

    def little(self, count):
        return int.from_bytes(self.raw(count), "little")

    def short(self):
        tag = self.take(2)
        return self.little(2) if tag == 0 else self.take(8) if tag == 1 else 0 if tag == 2 else 256

    def long(self):
        tag = self.take(2)
        assert tag != 3
        return self.little(4) if tag == 0 else self.take(8) if tag == 1 else 0

    def double(self):
        tag = self.take(2)
        assert tag != 3
        return struct.unpack("<d", self.raw(8))[0] if tag == 0 else 1.0 if tag == 1 else 0.0

    def handle(self, base=0):
        head = self.take(8)
        role, length = head >> 4, head & 15
        assert length <= 4
        value = int.from_bytes(self.raw(length), "big")
        if role in (6, 8):
            assert length == 0
            value = base + 1 if role == 6 else base - 1
        elif role in (10, 12):
            value = base + value if role == 10 else base - value
        assert 0 <= value <= 0xFFFFFFFF
        return role, length, value

    def text(self):
        return self.raw(2 * self.short()).decode("utf-16le")


def unpack_frame(data, handle_bits, expected_type, handle, reactors, xdict):
    end = len(data) * 8 - handle_bits
    body = Bits(data, 0, end)
    tag = body.take(2)
    kind = body.take(8) if tag == 0 else body.take(8) + 0x1F0 if tag == 1 else body.little(2)
    assert kind == expected_type and body.handle() == (0, 1 if handle < 256 else 2, handle)
    assert body.short() == 0 and body.long() == reactors and body.take(1) == xdict
    return body, end


def text_stream(data, end):
    footer = Bits(data, end - 17, end)
    count = footer.little(2)
    assert footer.take(1) == 1 and count <= end - 17
    return Bits(data, end - 17 - count, end - 17)


def handle_stream(data, end, base, expected, tail):
    reader = Bits(data, end)
    assert [reader.handle(base) for _ in expected] == expected
    assert reader.bits[reader.pos:reader.end] == tail


def check_material(data, bits, handle, peer):
    body, end = unpack_frame(data, bits, 504, handle, 1, 1)
    strings = text_stream(data, end)
    body.end = strings.pos
    assert strings.text() == peer["name"] and strings.text() == peer["description"]
    def color(prefix):
        method, factor = body.take(8), body.double()
        assert method == peer[prefix + ".flag"] and factor == peer[prefix + ".factor"]
        assert method == 0  # selected source uses inherited colors
    def material_map(prefix):
        assert body.double() == peer[prefix + ".blendfactor"]
        assert body.take(8) == peer[prefix + ".projection"]
        assert body.take(8) == peer[prefix + ".tiling"]
        assert body.take(8) == peer[prefix + ".autotransform"]
        assert [body.double() for _ in range(16)] == peer[prefix + ".transmatrix"]
        source = body.take(8)
        assert source == peer[prefix + ".source"]
        if source == 1:
            assert strings.text() == peer[prefix + ".filename"]
        else:
            assert source == 0 and prefix + ".filename" not in peer
    color("ambient_color"); color("diffuse_color"); material_map("diffusemap")
    color("specular_color"); material_map("specularmap")
    assert body.double() == peer["specular_gloss_factor"]
    material_map("reflectionmap")
    assert body.double() == peer["opacity_percent"]
    material_map("opacitymap"); material_map("bumpmap")
    assert body.double() == peer["refraction_index"]
    material_map("refractionmap")
    for name in ("translucence", "self_illumination", "reflectivity"):
        assert body.double() == peer[name]
    for name in ("illumination_model", "channel_flags", "mode"):
        assert body.long() == peer[name]
    assert body.pos == body.end and strings.pos == strings.end
    handle_stream(data, end, handle,
                  [(12, 1, 0x56), (4, 1, 0x56)], "111111")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "trace", "peer-json"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    assert hashlib.sha256(args.source.read_bytes()).hexdigest() == SOURCE_SHA
    matches = re.findall(r"ISO-GRAPH-FRAME handle=([0-9a-f]+) offset=(\d+) size=(\d+) handles=(\d+) data=([0-9a-f]+)", args.trace.read_text(errors="replace"))
    assert len(matches) == len(FRAMES)
    frames = {}
    for handle_text, offset, size, bits, encoded in matches:
        handle = int(handle_text, 16)
        assert handle in FRAMES and handle not in frames
        data = bytes.fromhex(encoded)
        expected_offset, expected_size, expected_bits, expected_sha = FRAMES[handle]
        assert (int(offset), int(size), int(bits)) == (expected_offset, expected_size, expected_bits)
        assert len(data) == expected_size and hashlib.sha256(data).hexdigest() == expected_sha
        frames[handle] = data
    peer = json.loads(args.peer_json.read_text())
    handled = [item for item in peer["OBJECTS"] if "handle" in item]
    objects = {item["handle"][2]: item for item in handled}
    assert len(handled) == len(objects) == 501
    classes = {item["number"]: item for item in peer["CLASSES"]}
    assert sum(item["number"] == 500 for item in peer["CLASSES"]) == 1
    assert sum(item["number"] == 504 for item in peer["CLASSES"]) == 1
    assert classes[500]["dxfname"] == "ACDBDICTIONARYWDFLT" and classes[500]["cppname"] == "AcDbDictionaryWithDefault" and classes[500]["num_instances"] == 1
    assert classes[504]["dxfname"] == "MATERIAL" and classes[504]["cppname"] == "AcDbMaterial" and classes[504]["num_instances"] == 3
    absolute = lambda reference: reference[-1]
    assert absolute(objects[0x10]["ownerhandle"]) == 0
    assert absolute(objects[0x10]["xdicobjhandle"]) == 0x107
    assert [absolute(item) for item in objects[0x10]["entries"]] == [4]
    assert absolute(objects[4]["ownerhandle"]) == 0x10
    assert absolute(objects[4]["xdicobjhandle"]) == 0x102
    assert absolute(objects[4]["plotstyle"]) == 5
    assert absolute(objects[4]["material"]) == 0x83
    assert absolute(objects[4]["ltype"]) == 8
    assert absolute(objects[5]["ownerhandle"]) == 6
    assert [absolute(item) for item in objects[5]["reactors"]] == [6]
    assert absolute(objects[6]["ownerhandle"]) == 7
    assert [absolute(item) for item in objects[6]["reactors"]] == [7]
    assert {key: absolute(value) for key, value in objects[6]["items"].items()} == {"Normal": 5}
    assert absolute(objects[6]["defaultid"]) == 5
    assert absolute(objects[7]["ownerhandle"]) == 0
    root_targets = (0x57,0x1F,0x0B,0x56,0xCC,0x20,0x21,0x06,0xAA,0x95,0x84,0x9D)
    assert tuple(absolute(value) for value in objects[7]["items"].values()) == root_targets
    assert absolute(objects[0x56]["ownerhandle"]) == 7
    assert [absolute(item) for item in objects[0x56]["reactors"]] == [7]
    assert {key: absolute(value) for key, value in objects[0x56]["items"].items()} == {
        "ByBlock": 0x82, "ByLayer": 0x81, "Global": 0x83}
    assert absolute(objects[0x102]["ownerhandle"]) == 4
    assert {key: absolute(value) for key, value in objects[0x102]["items"].items()} == {
        "ADSK_XREC_LAYER_RECONCILED": 0x103}
    assert absolute(objects[0x103]["ownerhandle"]) == 0x102
    assert [absolute(item) for item in objects[0x103]["reactors"]] == [0x102]
    assert absolute(objects[0x107]["ownerhandle"]) == 0x10
    assert {key: absolute(value) for key, value in objects[0x107]["items"].items()} == {
        "ACAD_LAYERSTATES": 0x108}
    assert absolute(objects[0x108]["ownerhandle"]) == 0x107
    assert [absolute(item) for item in objects[0x108]["reactors"]] == [0x107]
    assert not objects[0x108]["items"]
    for handle in (0x81, 0x82, 0x83):
        assert objects[handle]["type"] == 504
        assert absolute(objects[handle]["ownerhandle"]) == 0x56
        assert [absolute(item) for item in objects[handle]["reactors"]] == [0x56]
        check_material(frames[handle], FRAMES[handle][2], handle, objects[handle])
    expected = {
        0x10: (50, 0, 0, [(4,0,0), (3,2,0x107), (2,1,4)], "111111"),
        0x04: (51, 0, 0, [(10,1,0x10), (3,2,0x102), (5,0,0), (5,1,5), (5,1,0x83), (5,1,8)], "111111"),
        0x05: (80, 1, 1, [(6,0,6), (4,1,6)], ""),
        0x06: (500, 1, 1, [(6,0,7), (4,1,7), (2,1,5), (5,1,5)], "11"),
        0x07: (42, 0, 1, [(4,0,0)] + [(2,1,v) for v in (0x57,0x1F,0x0B,0x56,0xCC,0x20,0x21,0x06,0xAA,0x95,0x84,0x9D)], "1111"),
        0x56: (42, 1, 1, [(4,1,7),(4,1,7),(2,1,0x82),(2,1,0x81),(2,1,0x83)], "111111"),
        0x102: (42, 0, 1, [(4,1,4),(2,2,0x103)], "11"),
        0x103: (79, 1, 1, [(8,0,0x102),(4,2,0x102)], "1111"),
        0x107: (42, 0, 1, [(4,1,0x10),(2,2,0x108)], "11"),
        0x108: (42, 1, 1, [(8,0,0x107),(4,2,0x107)], "1111"),
    }
    for handle, (kind, reactors, xdict, tokens, tail) in expected.items():
        data = frames[handle]
        body, end = unpack_frame(data, FRAMES[handle][2], kind, handle, reactors, xdict)
        assert objects[handle]["type"] == kind
        handle_stream(data, end, handle, tokens, tail)
        if handle == 0x10:
            assert body.long() == 1 and body.take(1) == 0 and body.pos == body.end
        elif handle == 0x05:
            assert body.take(1) == 0 and body.pos == body.end
        elif handle == 0x103:
            assert body.long() == 3 and body.raw(3) == b"\x22\x01\x01"
            assert body.short() == 1 and body.take(1) == 0 and body.pos == body.end
            assert objects[handle]["xdata"] == [[290,1]]
        elif handle in (0x06, 0x07, 0x56, 0x102, 0x107, 0x108):
            peer_dict = objects[handle]
            count = body.long()
            assert count == len(peer_dict["items"]) and body.short() == peer_dict["cloning"]
            assert body.take(8) == peer_dict["is_hardowner"]
            if count:
                strings = text_stream(data, end)
                assert body.pos == strings.pos
                assert [strings.text() for _ in range(count)] == list(peer_dict["items"])
                assert strings.pos == strings.end
            else:
                assert body.take(1) == 0 and body.pos == body.end
        elif handle == 0x04:
            strings = text_stream(data, end)
            assert strings.text() == objects[handle]["name"] == "0" and strings.pos == strings.end
    print("PASS: 13 pinned source frames, detached names, 3 material bodies, XRECORD and complete observed handle tokens match independent source JSON")


if __name__ == "__main__":
    main()
