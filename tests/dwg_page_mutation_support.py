"""Checksum helpers for generated, uncompressed DWG negative controls."""
import struct
import zlib


def require(value, message):
    if not value:
        raise ValueError(message)


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def crc16(data):
    crc = 0xC0C1
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ ((crc & 1) * 0xA001)
    return crc


def find_page(data, section):
    found = []
    for offset in range(0x100, len(data) - 32):
        mask = 0x4164536B ^ offset
        if (u32(data, offset) ^ mask) != 0x4163043B:
            continue
        header = bytearray().join(
            struct.pack("<I", u32(data, offset + i) ^ mask)
            for i in range(0, 32, 4)
        )
        fields = struct.unpack("<8I", header)
        if fields[1] != section:
            continue
        require(fields[2] == fields[3] and fields[4] == 0
                and offset + 32 + fields[2] <= len(data),
                "page is not one uncompressed source page")
        payload = data[offset + 32:offset + 32 + fields[2]]
        require(zlib.adler32(payload, 0) & 0xFFFFFFFF == fields[7],
                "source page data checksum")
        header[24:28] = bytes(4)
        require(zlib.adler32(header, fields[7]) & 0xFFFFFFFF == fields[6],
                "source page header checksum")
        found.append((offset, header, fields[2]))
    require(len(found) == 1, "expected one matching source page")
    return found[0]


def reseal(data, offset, header, size):
    start = offset + 32
    checksum = zlib.adler32(data[start:start + size], 0) & 0xFFFFFFFF
    struct.pack_into("<I", header, 28, checksum)
    struct.pack_into("<I", header, 24, zlib.adler32(header, checksum) & 0xFFFFFFFF)
    mask = 0x4164536B ^ offset
    for index in range(0, 32, 4):
        struct.pack_into("<I", data, offset + index, u32(header, index) ^ mask)
