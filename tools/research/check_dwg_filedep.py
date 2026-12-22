#!/usr/bin/env python3
"""Check FileDepList replay against an instrumented LibreDWG reader.

Instrument a disposable checkout of LibreDWG with --instrument-source, build
its dwgread, then pass that executable as --reference. No library decoder is
used to obtain the reference section bytes.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

REFERENCE_COMMIT = "958072b601fdce976b7714818582c5696c3198d2"
WITNESS_HASH = "8e9750fd2f6af2134d3db0fecc940fb57312ce61d8c0c7299a184f5e2ea7529a"
STORED_WITNESS_HASH = "ff0a14256eb22c0547495691903976387eaedbdf80c5c4a3ba62ce5ee5a23cc0"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def instrument(root):
    injection = '''  const char *dump_path = getenv ("LIBDXFRW_FILEDEP_DUMP");
  if (dump_path)
    {
      FILE *dump = fopen (dump_path, "wb");
      if (dump)
        {
          fwrite (sec_dat.chain, 1, sec_dat.size, dump);
          fclose (dump);
        }
    }
'''
    needle = '  LOG_TRACE ("FileDepList (%" PRIuSIZE ")\\n-------------------\\n",\n             sec_dat.size);'
    for name in ("decode.c", "decode_r2007.c"):
        path = root / "src" / name
        source = path.read_text()
        if source.count(needle) != 1 or "LIBDXFRW_FILEDEP_DUMP" in source:
            raise ValueError(f"Unexpected or already instrumented source: {path}")
        path.write_text(source.replace(needle, injection + needle))


def run(args, **kwargs):
    return subprocess.run([str(arg) for arg in args], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          timeout=120, **kwargs).stdout


def check(probe, reference, witness, stored_witness):
    result = {"reference_commit": REFERENCE_COMMIT,
              "scope": "FileDepList section bytes only, not whole drawing replay",
              "generated": [], "witness": None}
    with tempfile.TemporaryDirectory(prefix="libdxfrw-filedep-") as temp:
        directory = Path(temp)

        def compare(source, label):
            copy = directory / (label + "-copy.dwg")
            run([probe, "--replay", source, copy])
            sections = []
            decoded = []
            for index, drawing in enumerate((source, copy)):
                candidate = directory / f"{label}-{index}-candidate.bin"
                independent = directory / f"{label}-{index}-reference.bin"
                run([probe, "--extract", drawing, candidate])
                env = dict(os.environ, LIBDXFRW_FILEDEP_DUMP=str(independent))
                run([reference, "-v2", "-O", "JSON", "-o",
                     directory / f"{label}-{index}.json", drawing], env=env)
                if candidate.read_bytes() != independent.read_bytes():
                    raise ValueError(f"Independent section differs for {label}/{index}")
                sections.append(candidate.read_bytes())
                decoded.append(json.loads((directory / f"{label}-{index}.json").read_text())["FileDepList"])
            if sections[0] != sections[1] or decoded[0] != decoded[1]:
                raise ValueError(f"Replay differs for {label}")
            return sections[0], decoded[0]

        for version in ("AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
            source = directory / (version + ".dwg")
            run([probe, "--generate", version, source])
            data, fields = compare(source, version)
            if fields["features"] != ["Acad:Image", "Acad:Text"] or len(fields["files"]) != 600:
                raise ValueError(f"Unexpected feature or file count for {version}")
            for i, row in enumerate(fields["files"]):
                expected = dict(filename=f"assets/file-{i}.dat", filepath="/drawing/assets",
                                fingerprint=f"fingerprint-{i}", version=f"version-{i}",
                                feature_index=i % 2, timestamp=123456+i, filesize=1024+i,
                                affects_graphics=i % 2, refcount=1)
                if row != expected:
                    raise ValueError(f"Unexpected {version} file {i}")
            edited = directory / (version + "-edited.dwg")
            run([probe, "--edit", source, edited])
            edited_json = directory / (version + "-edited.json")
            edited_bytes = directory / (version + "-edited.bin")
            run([probe, "--extract", edited, edited_bytes])
            reference_bytes = directory / (version + "-edited-reference.bin")
            run([reference, "-v2", "-O", "JSON", "-o", edited_json, edited],
                env=dict(os.environ, LIBDXFRW_FILEDEP_DUMP=str(reference_bytes)))
            fields["files"][0]["filename"] = "assets/file-X.dat"
            if (json.loads(edited_json.read_text())["FileDepList"] != fields
                    or edited_bytes.read_bytes() != reference_bytes.read_bytes()
                    or sum(a != b for a, b in zip(data, edited_bytes.read_bytes())) != 1
                    or len(data) != len(edited_bytes.read_bytes())):
                raise ValueError(f"Unexpected edit for {version}")
            result["generated"].append({"version": version, "files": 600,
                                        "section_sha256": digest(data), "edit_verified": True})
        if witness:
            if digest(witness.read_bytes()) != WITNESS_HASH:
                raise ValueError("Witness hash differs from pinned source")
            data, _ = compare(witness.resolve(), "leader")
            result["witness"] = {
                "source": "https://github.com/LibreDWG/libredwg/blob/" + REFERENCE_COMMIT
                          + "/test/test-data/2007/Leader.dwg",
                "source_sha256": WITNESS_HASH, "version": "AC1021",
                "section_sha256": digest(data), "section_bytes": len(data),
                "provenance": "Public fixture; original producer not independently verified"}
        if stored_witness:
            if digest(stored_witness.read_bytes()) != STORED_WITNESS_HASH:
                raise ValueError("Stored-page witness hash differs from pinned source")
            data, _ = compare(stored_witness.resolve(), "stored-leader")
            result["stored_page_witness"] = {
                "source": "https://github.com/LibreDWG/libredwg/blob/" + REFERENCE_COMMIT
                          + "/test/test-data/2004/Leader.dwg",
                "source_sha256": STORED_WITNESS_HASH, "version": "AC1018",
                "section_sha256": digest(data), "section_bytes": len(data),
                "page_layout": "Stored page uSize includes the 32-byte physical header",
                "provenance": "Public fixture; original producer not independently verified"}
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--instrument-source", type=Path)
    parser.add_argument("--probe", type=Path)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--witness", type=Path)
    parser.add_argument("--stored-witness", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.instrument_source:
        instrument(args.instrument_source)
        return
    if not args.probe or not args.reference or not args.output:
        parser.error("--probe, --reference and --output are required")
    result = check(args.probe.resolve(), args.reference.resolve(), args.witness, args.stored_witness)
    args.output.write_text(json.dumps(result, indent=2) + "\n")


if __name__ == "__main__":
    main()
