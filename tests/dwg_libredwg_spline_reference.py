#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare pinned fit-point SPLINE samples with LibreDWG and AutoCAD dumps."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess

# LibreDWG test-data at d613631303af6599e1c36ef3a45c581c95fcc96c.
SAMPLES = {
    "2010": ("AC1024", "c0367bedcf8d1d4e65ba96faf9961597e5ca72c4964f5583168358e5be119df8",
             "4e887a51d29763b550c2f905eacdcf6185aee3f866effa3218a112056827d018"),
    "2013": ("AC1027", "1c5c3c865724b8c37275faa16f9ea0c6064530b5b8c251130cc84019ef495972",
             "785c7c293ab5b404bd65f7397fb2a8bbfe925bbd9d4f906041cb7c0beca6e18e"),
    "2018": ("AC1032", "5b26288f75649b9fa6a4ec2346b0d3f0442009ef5bac867dcf460e940a372a15",
             "785c7c293ab5b404bd65f7397fb2a8bbfe925bbd9d4f906041cb7c0beca6e18e"),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def close(actual, expected):
    if isinstance(actual, list) and isinstance(expected, list):
        return len(actual) == len(expected) and all(close(a, b) for a, b in zip(actual, expected))
    if isinstance(actual, (int, float)) and isinstance(expected, (int, float)):
        return math.isclose(actual, expected, rel_tol=1e-12, abs_tol=1e-14)
    return actual == expected


def check_sample(root, year, probe, dwgread):
    version, dwg_hash, txt_hash = SAMPLES[year]
    path = root / year / "Spline.dwg"
    dump = path.with_suffix(".txt")
    data, text = path.read_bytes(), dump.read_bytes()
    require(data[:6] == version.encode() and hashlib.sha256(data).hexdigest() == dwg_hash,
            f"{path}: version or SHA-256 differs")
    require(hashlib.sha256(text).hexdigest() == txt_hash, f"{dump}: SHA-256 differs")
    properties = text.decode("utf-8", errors="replace")

    def property_value(name):
        matches = re.findall(r"^;\s+" + re.escape(name) + r"\s*=\s*(.*?)\s*$",
                             properties, re.MULTILINE)
        require(len(matches) == 1, f"{dump}: expected one {name}")
        return matches[0]

    reference = json.loads(subprocess.check_output(
        [dwgread, "-O", "minJSON", str(path)], stderr=subprocess.PIPE, timeout=120))
    refs = [obj for obj in reference["OBJECTS"] if obj.get("entity") == "SPLINE"]
    rows = [json.loads(line) for line in subprocess.check_output(
        [probe, str(path)], stderr=subprocess.PIPE, timeout=120).splitlines()]
    require(len(refs) == len(rows) == 1, f"{year}: expected one SPLINE in each reader")
    ref, actual = refs[0], rows[0]
    expected = {
        "handle": ref["handle"][-1], "scenario": ref["scenario"], "degree": ref["degree"],
        "counts": [len(ref.get("knots", [])), len(ref.get("ctrl_pts", [])),
                   len(ref.get("fit_pts", []))],
        "fit": ref.get("fit_pts", []), "knots": ref.get("knots", []),
        "weights": ref.get("weights", []), "control": ref.get("ctrl_pts", []),
    }
    if year != "2010":
        expected.update(splineflags=ref["splineflags"], knotparam=ref["knotparam"])
    else:
        require("splineflags" not in ref and "knotparam" not in ref,
                f"{year}: unexpected pre-R2013 fields")
    for key, value in expected.items():
        require(close(actual[key], value), f"{year}: {key} differs from LibreDWG")
    require(close(actual["tolerances"][2], ref["fit_tol"]), f"{year}: fit tolerance differs")

    # The VLA dump abbreviates the coordinate arrays and reports evaluated
    # control points for fit-point splines. Compare only the displayed values.
    require(actual["handle"] == int(property_value("Handle (RO)").strip('"'), 16),
            f"{year}: handle differs from AutoCAD")
    require(actual["degree"] == int(property_value("Degree (RO)")),
            f"{year}: degree differs from AutoCAD")
    require(len(actual["fit"]) == int(property_value("NumberOfFitPoints (RO)")),
            f"{year}: fit count differs from AutoCAD")
    require(close(actual["tolerances"][2], float(property_value("FitTolerance"))),
            f"{year}: fit tolerance differs from AutoCAD")
    for bit, name in [(1, "Closed (RO)"), (2, "IsPeriodic (RO)"),
                      (4, "IsRational (RO)"), (8, "IsPlanar (RO)")]:
        require(bool(actual["flags"] & bit) == bool(int(property_value(name))),
                f"{year}: {name} differs from AutoCAD")
    if year != "2010":
        require(actual["knotparam"] == int(property_value("KnotParameterization")),
                f"{year}: knot parameter differs from AutoCAD")
    displayed = property_value("FitPoints").strip("() ").split("...")[0].split()
    flat = [coord for point in actual["fit"] for coord in point]
    require(0 < len(displayed) <= len(flat) and all(
        math.isclose(float(a), b, rel_tol=1e-5, abs_tol=1e-10)
        for a, b in zip(displayed, flat)), f"{year}: displayed fit points differ from AutoCAD")
    print(f"{year} {version}: SPLINE {actual['handle']:X} fit-point fields match")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", required=True)
    parser.add_argument("--dwgread", required=True)
    parser.add_argument("--dir", type=Path, required=True)
    parser.add_argument("--year", choices=SAMPLES, required=True)
    args = parser.parse_args()
    check_sample(args.dir, args.year, args.probe, args.dwgread)


if __name__ == "__main__":
    main()
