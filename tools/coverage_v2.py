#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate and compare the operation evidence ledger for PR 106."""
import argparse
import csv
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "metrics/coverage-v2"
OPS = ("dwg_decode", "dwg_encode", "dxf_read", "dxf_write")
STATES = ("unknown", "blocked", "partial", "verified", "n/a")
VERSIONS = {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"}
MIN_VERIFIED_DEPTH = {"dwg_decode": 3, "dxf_read": 3, "dwg_encode": 4, "dxf_write": 4}
DEFAULT = {"state": "unknown", "depth": 0, "versions": [], "witnesses": [],
           "reason": "Operation and version evidence not yet reviewed.", "owner": ""}


def validate(rows, check_files=False):
    ids, names = set(), {}
    for row in rows:
        key = row["id"]
        if key in ids:
            raise ValueError(f"duplicate identity: {key}")
        ids.add(key)
        # Names are scoped to the source population and record kind.
        scope = row["kind"]
        for name in [row["name"], *row["aliases"]]:
            alias = (scope, name.upper())
            if alias in names and names[alias] != key:
                raise ValueError(f"alias collision: {alias}")
            names[alias] = key
        if set(row["operations"]) != set(OPS):
            raise ValueError(f"missing or extra operation: {key}")
        for op, cell in row["operations"].items():
            state, depth = cell["state"], cell["depth"]
            if (state not in STATES or type(depth) is not int or not 0 <= depth <= 4
                    or not set(cell["versions"]) <= VERSIONS or not cell["reason"]):
                raise ValueError(f"invalid cell: {key}:{op}")
            if state == "n/a" and (not cell.get("rule") or not cell["versions"] or depth):
                raise ValueError(f"unjustified n/a: {key}:{op}")
            if (state in ("partial", "verified") or depth > 0) and (
                    not cell["witnesses"] or not cell["versions"] or not cell.get("owner")):
                raise ValueError(f"missing evidence: {key}:{op}")
            qualification_files = []
            if state == "verified":
                if depth < MIN_VERIFIED_DEPTH[op]:
                    raise ValueError(f"insufficient verified depth: {key}:{op}")
                qualifications = cell.get("qualification", {})
                if set(qualifications) != set(cell["versions"]):
                    raise ValueError(f"missing version qualification: {key}:{op}")
                for version, proof in qualifications.items():
                    required = {"profile", "fields", "independent", "graph"}
                    if op in ("dwg_encode", "dxf_write"):
                        required.add("readback")
                    if not isinstance(proof, dict) or any(
                            not isinstance(proof.get(field), str) or not proof[field].strip()
                            for field in required):
                        raise ValueError(f"incomplete qualification: {key}:{op}:{version}")
                    # A graph exclusion needs an explicit reason. All other evidence
                    # points to a committed artifact for review.
                    for field in required - {"profile"}:
                        value = proof[field]
                        if field == "graph" and value.startswith("n/a: "):
                            if not value[5:].strip():
                                raise ValueError(f"unjustified graph exclusion: {key}:{op}")
                        else:
                            qualification_files.append(value)
                    if proof["independent"] == cell["owner"]:
                        raise ValueError(f"independent evidence is owner: {key}:{op}")
            if check_files:
                for witness in [*cell["witnesses"], *qualification_files,
                                *([cell["owner"]] if cell.get("owner") else [])]:
                    path = ROOT / witness
                    if not path.is_file() or not path.resolve().is_relative_to(ROOT):
                        raise ValueError(f"missing witness: {witness}")
    return ids


def build():
    evidence = json.loads((DATA / "evidence.json").read_text())
    rows = []
    with (DATA / "inventory.tsv").open(newline="") as f:
        for record in csv.DictReader(f, delimiter="\t"):
            extra = evidence.pop(record["id"], {})
            operations = {op: dict(DEFAULT) for op in OPS}
            for op, cell in extra.get("operations", {}).items():
                if op not in OPS:
                    raise ValueError(f"unknown operation: {op}")
                operations[op] = cell
            rows.append(dict(record, aliases=extra.get("aliases", []),
                             operations=operations))
    if evidence:
        raise ValueError(f"unknown evidence identities: {sorted(evidence)}")
    validate(rows, check_files=True)
    return rows


def compare(before, after):
    validate(before)
    validate(after)
    current = {r["id"]: r for r in after}
    errors = []
    for old in before:
        key = old["id"]
        new = current.get(key)
        if new is None:
            errors.append(f"removed identity: {key}")
            continue
        if old["kind"] != new["kind"] or old["name"] != new["name"]:
            errors.append(f"changed identity: {key}")
        if old.get("source") != new.get("source"):
            errors.append(f"changed source citation, review required: {key}")
        if not set(old["aliases"]) <= set(new["aliases"]):
            errors.append(f"removed alias: {key}")
        for op in OPS:
            a, b = old["operations"][op], new["operations"][op]
            if a.get("owner") and a["owner"] != b.get("owner"):
                errors.append(f"changed owner, review required: {key}:{op}")
            if any(b.get("qualification", {}).get(v) != proof
                   for v, proof in a.get("qualification", {}).items()):
                errors.append(f"changed qualification, review required: {key}:{op}")
            if (b["depth"] < a["depth"]
                    or (a["state"] == "partial" and b["state"] not in ("partial", "verified"))
                    or (a["state"] == "blocked" and b["state"] == "unknown")
                    or (a["state"] == "n/a" and b["state"] != "n/a")
                    or not set(a["versions"]) <= set(b["versions"])
                    or not set(a["witnesses"]) <= set(b["witnesses"])
                    or (a["state"] == "verified" and b["state"] != "verified")
                    or (b["state"] == "n/a" and a["state"] != "n/a")):
                errors.append(f"lost operation evidence: {key}:{op}")
    return errors


def render(rows):
    lines = ["# Coverage status", "", "Generated by tools/coverage_v2.py. "
             "Rows are candidates, not a claim of support.", "",
             "| Population | Rows | " + " | ".join(OPS) + " |",
             "|---|---:|" + "---:|" * len(OPS)]
    for kind in sorted({r["kind"] for r in rows}):
        group = [r for r in rows if r["kind"] == kind]
        cells = [f"{sum(r['operations'][op]['state'] == 'verified' for r in group)}/{len(group)}"
                 for op in OPS]
        lines.append(f"| {kind} | {len(group)} | " + " | ".join(cells) + " |")
    lines += ["", "## Evidence states", "",
              "| Operation | " + " | ".join(STATES) + " |",
              "|---|" + "---:|" * len(STATES)]
    for op in OPS:
        counts = [sum(r["operations"][op]["state"] == state for r in rows)
                  for state in STATES]
        lines.append(f"| {op} | " + " | ".join(map(str, counts)) + " |")
    lines += ["", "## Reviewed version evidence", "",
              "| Version | " + " | ".join(OPS) + " |",
              "|---|" + "---:|" * len(OPS)]
    for version in sorted(VERSIONS):
        counts = [sum(version in r["operations"][op]["versions"] for r in rows)
                  for op in OPS]
        lines.append(f"| {version} | " + " | ".join(map(str, counts)) + " |")
    lines += ["", "Version counts include partial evidence. The populations overlap. "
              "See metrics/coverage-v2.json for individual witnesses, reasons and depth."]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--compare", type=Path)
    args = parser.parse_args()
    rows = build()
    output = json.dumps({"schema": 2, "rows": rows}, separators=(",", ":")) + "\n"
    markdown = render(rows)
    paths = ((ROOT / "metrics/coverage-v2.json", output), (ROOT / "docs/STATUS.md", markdown))
    if args.write:
        for path, content in paths:
            path.write_text(content)
    if args.check:
        for path, content in paths:
            if not path.exists() or path.read_text() != content:
                raise ValueError(f"stale generated file: {path}")
    if args.compare:
        base = json.loads(args.compare.read_text())
        if base["schema"] != 2:
            raise ValueError("unsupported baseline schema")
        errors = compare(base["rows"], rows)
        if errors:
            raise ValueError("\n".join(errors))
    print(f"coverage v2: {len(rows)} candidate rows")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, OSError) as exc:
        print(exc, file=sys.stderr)
        sys.exit(1)
