#!/usr/bin/env python3
"""Compare file-preview chunks with LibreDWG's independent thumbnail chain."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

HASHES = {
    "AC1021": "70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a",
    "AC1024": "53ecc28e54ff0bbfb022989c47fd1cb16eb07a98825309b66cdf316d900fe4ce",
    "AC1027": "4c63508dd794d5cdfb56c60aded47928999b02619ea8c2ef435a4b74e60d24d6",
    "AC1032": "0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528",
}


def compare(reader, dwgread, path, expected_hash):
    source = path.read_bytes()
    if expected_hash and hashlib.sha256(source).hexdigest() != expected_hash:
        raise ValueError(f"unexpected witness hash: {path}")
    position = struct.unpack_from("<I", source, 13)[0]
    oracle = subprocess.run([dwgread, "-O", "JSON", str(path)], check=True,
                            capture_output=True, text=True)
    chain = bytes.fromhex(json.loads(oracle.stdout)["THUMBNAILIMAGE"]["chain"])
    length = struct.unpack_from("<I", chain)[0]
    end = bytes.fromhex("E0DA92F82BC9D7D762A835C062BBEFD4")
    if source[:6] == b"AC1015":
        valid_chain = (len(chain) == 4 + length
                       and source[position + 20 + length:position + 36 + length] == end)
    else:
        valid_chain = len(chain) == 20 + length and chain[-16:] == end
    if not valid_chain:
        raise ValueError("unexpected LibreDWG preview chain length")
    count = chain[4]
    expected = []
    for index in range(count):
        code, start, size = struct.unpack_from("<BII", chain, 5 + 9 * index)
        relative = start - (position + 16)
        payload_end = len(chain) if source[:6] == b"AC1015" else len(chain) - 16
        if relative < 0 or relative + size > payload_end:
            raise ValueError("LibreDWG preview directory exceeds chain")
        expected.append((code, chain[relative:relative + size]))
    native = subprocess.check_output([reader, "--dump", str(path)], text=True)
    actual = []
    for line in native.splitlines():
        code, data = line.split(" ", 1)
        actual.append((int(code), bytes.fromhex(data)))
    if not expected or actual != expected:
        raise ValueError(f"preview chunks differ: {path}")
    return [(code, len(data)) for code, data in actual]



def check_oda_replay(reader, converter, source):
    """Require ODA to open and resave each version with the same preview bytes."""
    expected = subprocess.check_output([reader, "--dump", str(source)])
    if not expected:
        raise ValueError("source has no preview")
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        incoming, outgoing = root / "input", root / "output"
        incoming.mkdir()
        outgoing.mkdir()
        for version in ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
            command = [reader, "--replay", str(source), str(incoming / (version + ".dwg"))]
            if version != "AC1015":
                command.append(version)
            subprocess.run(command, check=True)
        subprocess.run([converter, str(incoming), str(outgoing), "ACAD2018", "DWG",
                        "0", "0", "*.dwg"], check=True, timeout=120,
                       capture_output=True)
        failures = []
        for version in ("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
            output = outgoing / (version + ".dwg")
            error = outgoing / (version + ".dwg.err")
            if error.exists() or not output.exists():
                failures.append(version + " rejected by ODA")
                continue
            actual = subprocess.run([reader, "--dump", str(output)], capture_output=True)
            if actual.returncode or actual.stdout != expected:
                failures.append(version + " preview changed after ODA resave")
            else:
                print(version, "ODA preview matches")
        if failures:
            raise ValueError("; ".join(failures))

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--reader", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--replay-ac1015", action="store_true")
    parser.add_argument("--replay-all", action="store_true")
    parser.add_argument("--oda-converter", help="also verify native ODA resave of all six versions")
    args = parser.parse_args()
    for version, digest in HASHES.items():
        chunks = compare(args.reader, args.dwgread, args.directory / (version + ".dwg"), digest)
        print(version, chunks)
        targets = []
        if args.replay_ac1015 and version in ("AC1021", "AC1024"):
            targets.append("AC1015")
        if args.replay_all:
            targets.extend(("AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032")
                           if version in ("AC1021", "AC1024") else ("AC1027", "AC1032"))
        for target in dict.fromkeys(targets):
            source = args.directory / (version + ".dwg")
            with tempfile.TemporaryDirectory() as directory:
                output = Path(directory) / "replay.dwg"
                command = [args.reader, "--replay", str(source), str(output)]
                if target != "AC1015":
                    command.append(target)
                subprocess.run(command, check=True)
                compare(args.reader, args.dwgread, output, None)
                dumps = [subprocess.check_output([args.reader, "--dump", str(p)])
                         for p in (source, output)]
                if dumps[0] != dumps[1]:
                    raise ValueError(f"{version} to {target} replay differs from source")
                print(version, "to", target, "replay matches")
    if args.oda_converter:
        check_oda_replay(args.reader, args.oda_converter, args.directory / "AC1021.dwg")


if __name__ == "__main__":
    main()
