#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare same-version SummaryInfo replay with LibreDWG's independent decoder."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

HASHES = {
    "AC1021": "70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a",
    "AC1024": "53ecc28e54ff0bbfb022989c47fd1cb16eb07a98825309b66cdf316d900fe4ce",
    "AC1027": "4c63508dd794d5cdfb56c60aded47928999b02619ea8c2ef435a4b74e60d24d6",
    "AC1032": "0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528",
}


def summary(dwgre, path):
    result = subprocess.run([dwgre, "-O", "JSON", str(path)], check=True,
                            capture_output=True, text=True, timeout=60)
    return json.loads(result.stdout)["SummaryInfo"]


def long_title():
    state = 12345
    title = []
    for _ in range(900):
        state = (state * 1664525 + 1013904223) & 0xffffffff
        title.append(chr(33 + ((state >> 16) % 94)))
    return "".join(title)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--directory", type=Path)
    parser.add_argument("--oda-converter")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        native_inputs, native_outputs = root / "native-input", root / "native-output"
        edited_inputs, edited_outputs = root / "edited-input", root / "edited-output"
        for directory in (native_inputs, native_outputs, edited_inputs, edited_outputs):
            directory.mkdir()
        for version in ("AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
            generated = native_inputs / (version + ".dwg")
            subprocess.run([args.probe, "--generate", version, str(generated)],
                           check=True, timeout=60)
            observed = summary(args.dwgread, generated)
            for field, expected in {"TITLE": "Title", "AUTHOR": "Author",
                                    "HYPERLINKBASE": "Base"}.items():
                if observed[field] != expected:
                    raise ValueError(f"{version}: incorrect {field}")
            if observed.get("props") != [{"tag": "Project", "value": "Example"}]:
                raise ValueError(f"{version}: incorrect properties")
            sources = [generated]
            if args.directory and version in HASHES:
                source = args.directory / (version + ".dwg")
                if hashlib.sha256(source.read_bytes()).hexdigest() != HASHES[version]:
                    raise ValueError(f"{version}: unexpected witness hash")
                sources.append(source)
            for index, source in enumerate(sources):
                replay = root / (version + f"-replay-{index}.dwg")
                subprocess.run([args.probe, "--replay", str(source), str(replay)],
                               check=True, timeout=60)
                if summary(args.dwgread, source) != summary(args.dwgread, replay):
                    raise ValueError(f"{version}: SummaryInfo changed on replay")
                edited = root / (version + f"-typed-{index}.dwg")
                subprocess.run([args.probe, "--typed-edit", str(source), str(edited)],
                               check=True, timeout=60)
                expected = summary(args.dwgread, source)
                expected["TITLE"] = "Café" if version == "AC1018" else "Café 🗺"
                expected.setdefault("props", []).append({"tag": "Edited", "value": "Åsa"})
                if summary(args.dwgread, edited) != expected:
                    raise ValueError(f"{version}: typed edit changed unrelated fields")
                long_edited = root / (version + f"-long-{index}.dwg")
                subprocess.run([args.probe, "--typed-long", str(source), str(long_edited)],
                               check=True, timeout=60)
                expected["TITLE"] = long_title()
                if summary(args.dwgread, long_edited) != expected:
                    raise ValueError(f"{version}: long SummaryInfo changed on readback")
                if index == 0:
                    (edited_inputs / (version + ".dwg")).write_bytes(edited.read_bytes())
            print(version, "SummaryInfo and typed edit match")
        if args.oda_converter:
            subprocess.run([args.oda_converter, str(native_inputs), str(native_outputs),
                            "ACAD2018", "DWG", "0", "0", "*.dwg"], check=True, timeout=180,
                           capture_output=True)
            for source in native_inputs.glob("*.dwg"):
                result = native_outputs / source.name
                observed = summary(args.dwgread, result)
                if (observed.get("TITLE") != "Title" or observed.get("AUTHOR") != "Author"
                        or observed.get("HYPERLINKBASE") != "Base"
                        or observed.get("props") != [{"tag": "Project", "value": "Example"}]):
                    raise ValueError(f"{source.name}: SummaryInfo changed after ODA resave")
                print(source.stem, "ODA SummaryInfo matches")
            subprocess.run([args.oda_converter, str(edited_inputs), str(edited_outputs),
                            "ACAD2018", "DWG", "0", "0", "*.dwg"], check=True, timeout=180,
                           capture_output=True)
            for source in edited_inputs.glob("*.dwg"):
                observed = summary(args.dwgread, edited_outputs / source.name)
                title = "Café" if source.stem == "AC1018" else "Café 🗺"
                if (observed.get("TITLE") != title
                        or observed.get("props", [])[-1:] != [{"tag": "Edited", "value": "Åsa"}]):
                    raise ValueError(f"{source.name}: typed edit changed after ODA resave")
                print(source.stem, "ODA typed edit matches")


if __name__ == "__main__":
    main()
