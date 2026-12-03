#!/usr/bin/env python3
"""Read-only source-file triage against the locked LibreCAD snapshot.

All inputs come from a specified committed libdxfrw tree. The family labels
are filename-based review hints, not route attribution or support claims.
No workspace files, drawing payloads, allowlists, or support claims are changed.
"""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from parity_extra_sources import git_source_verifier, is_reviewable_source, validate_extra_sources


# Ordered rules may overlap deliberately: a TABLE-owned XRECORD needs review
# under both families. Substrings are only a starting point for a reviewer.
FAMILY_RULES = (
    ("tables-and-fields", ("table", "cellstyle", "datatable", "dxffield")),
    ("materials-and-rendering", ("material", "plotstyle", "plotsettings", "render", "transparency", "mleadercolor")),
    ("blocks-and-compounds", ("dxfblock", "space_block", "dxfcompound", "attdef")),
    ("coordinates-and-geometry", ("extrusion", "planar_line", "hatchboundary", "dxf_line")),
    ("raster-and-underlays", ("raster", "image", "underlay")),
    ("symbols-and-text", ("cptable", "textcodec", "symbol", "stylefont", "viewucs", "ltype", "bound_layer")),
    ("layouts-and-views", ("layout", "viewucs")),
    ("dimensions-and-annotation", ("dimvar", "attdef")),
    ("dictionaries-and-metadata", ("dictionary", "xrecord", "sortents")),
    ("container-and-framing", ("dwgreader", "dwgwriter", "dwgbuffer", "dwgutil", "dwg_wire", "dwgheader", "dwg_header", "dwgtemplate", "dwgappinfo")),
    ("modeler-and-data-storage", ("acis", "datastorage", "sabheader")),
    ("proxy-graphics", ("proxygraphic",)),
    ("export-and-inspection", ("dxfwriter", "dxfreader", "dxf_staged", "dxfphysical", "dxfobjectphysical", "dxfwholesource", "dxfidentity", "dxfentities", "dxfnumber", "dxfvalue", "dxfparser")),
    ("diagnostics-and-safety", ("drw_dbg", "dwgsafety", "transaction", "handle_allocator", "dwgvaluekind")),
)
SHARED_PATHS = {
    "src/drw_base.cpp", "src/drw_base.h", "src/drw_classes.cpp", "src/drw_classes.h",
    "src/drw_entities.cpp", "src/drw_entities.h", "src/drw_header.cpp", "src/drw_header.h",
    "src/drw_interface.h", "src/drw_objects.cpp", "src/drw_objects.h",
    "src/libdwgr.cpp", "src/libdwgr.h", "src/libdxfrw.cpp", "src/libdxfrw.h",
    "src/drw_dxf_capabilities.h",
}


def classify(path):
    """Return overlapping, non-authoritative labels and their matched rules."""
    lower = path.lower()
    hits = [(family, [token for token in terms if token in lower])
            for family, terms in FAMILY_RULES]
    hints = {family: terms for family, terms in hits if terms}
    if path in SHARED_PATHS:
        hints["shared-multiple-families"] = ["explicit shared-source path"]
    return hints or {"unclassified": ["no filename rule matched"]}


def run_git(root, *args):
    result = subprocess.run(["git", "-C", str(root), *args], stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, check=False)
    if result.returncode:
        raise ValueError("git %s failed: %s" % (args[0], result.stderr.decode("utf-8", "replace").strip()))
    return result.stdout


def committed(root, commit, path):
    return run_git(root, "show", "%s:%s" % (commit, path))


def source_tree(root, commit):
    records = run_git(root, "ls-tree", "-r", "-z", commit, "--", "src").split(b"\0")
    files = {}
    for record in records:
        if not record:
            continue
        try:
            meta, raw_path = record.split(b"\t", 1)
            mode, kind, blob = meta.decode("ascii").split(" ")
            path = raw_path.decode("utf-8")
        except (ValueError, UnicodeDecodeError) as exc:
            raise ValueError("invalid Git source tree record") from exc
        if kind != "blob" or mode not in ("100644", "100755"):
            raise ValueError("unsupported source file type: " + path)
        if not is_reviewable_source(path):
            continue
        if path in files:
            raise ValueError("duplicate source file: " + path)
        files[path] = {"mode": mode, "blob": blob}
    return files


def blob_sha256(root, blob_ids):
    """Hash tracked Git blobs using one bounded batch process, not worktree data."""
    ids = sorted(set(blob_ids))
    proc = subprocess.Popen(["git", "-C", str(root), "cat-file", "--batch"],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    result = {}
    try:
        # Feed and read one object at a time to avoid filling either pipe.
        for blob in ids:
            proc.stdin.write(blob.encode("ascii") + b"\n")
            proc.stdin.flush()
            header = proc.stdout.readline().split()
            if len(header) != 3 or header[0].decode("ascii") != blob or header[1] != b"blob":
                raise ValueError("invalid Git blob response for " + blob)
            remaining = int(header[2])
            digest = hashlib.sha256()
            while remaining:
                chunk = proc.stdout.read(min(remaining, 1024 * 1024))
                if not chunk:
                    raise ValueError("truncated Git blob: " + blob)
                digest.update(chunk)
                remaining -= len(chunk)
            if proc.stdout.read(1) != b"\n":
                raise ValueError("invalid Git blob terminator: " + blob)
            result[blob] = digest.hexdigest()
        proc.stdin.close()
        if proc.wait() != 0:
            raise ValueError("git cat-file --batch failed")
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        if proc.stdout:
            proc.stdout.close()
        if proc.stderr:
            proc.stderr.close()
    return result


def target_manifest(data, lock):
    manifest = lock.get("manifest")
    if not isinstance(manifest, dict):
        raise ValueError("invalid committed target manifest lock")
    if hashlib.sha256(data).hexdigest() != manifest.get("sha256"):
        raise ValueError("target manifest SHA-256 disagrees with committed lock")
    target_root = lock.get("libreCAD", {}).get("sourceRoot")
    if target_root != "libraries/libdxfrw/src":
        raise ValueError("unsupported target source root")
    entries = {}
    row_count = 0
    for raw in data.decode("utf-8").splitlines():
        if not raw or raw.startswith("#"):
            continue
        columns = raw.split("|")
        if len(columns) != 4:
            raise ValueError("invalid target manifest row")
        path, mode, blob, _ = columns
        row_count += 1
        if not path.startswith(target_root + "/") or not path.endswith((".h", ".cpp")):
            continue
        relative = "src/" + path[len(target_root) + 1:]
        if relative in entries or mode not in ("100644", "100755") or not re.fullmatch(r"[0-9a-f]{40}", blob):
            raise ValueError("duplicate or invalid target source entry: " + relative)
        entries[relative] = {"mode": mode, "blob": blob}
    if row_count != manifest.get("entries"):
        raise ValueError("target manifest row count disagrees with committed lock")
    return entries


def allowed(path, paths):
    return any(path == entry or (entry.endswith("/") and path.startswith(entry)) for entry in paths)


def report(root, revision):
    if run_git(root, "rev-parse", "--show-object-format").strip() != b"sha1":
        raise ValueError("the locked target manifest requires SHA-1 Git object IDs")
    commit = run_git(root, "rev-parse", "--verify", revision + "^{commit}").decode("ascii").strip()
    lock = json.loads(committed(root, commit, "metadata/libdxfrw-target-lock.json"))
    target = lock.get("libreCAD") if isinstance(lock, dict) else None
    target_commit = target.get("commit") if isinstance(target, dict) else None
    target_repository = target.get("repository") if isinstance(target, dict) else None
    manifest_lock = lock.get("manifest") if isinstance(lock, dict) else None
    if not isinstance(lock, dict) or lock.get("schema") != 1 or not isinstance(target_commit, str) \
            or not re.fullmatch(r"[0-9a-f]{40}", target_commit) or not isinstance(manifest_lock, dict) \
            or not isinstance(target_repository, str) or not target_repository.strip():
        raise ValueError("invalid committed source lock")
    manifest_path = manifest_lock.get("path")
    if manifest_path != "metadata/libdxfrw-target-source-manifest.txt":
        raise ValueError("unexpected target manifest path")
    targets = target_manifest(committed(root, commit, manifest_path), lock)
    candidate = source_tree(root, commit)
    allowlist = json.loads(committed(root, commit, "metadata/adaptation-allowlist.json"))
    if not isinstance(allowlist, dict) or allowlist.get("schema") != 1 or not isinstance(allowlist.get("allowedPaths"), list) or not isinstance(allowlist.get("entries"), list):
        raise ValueError("invalid committed adaptation allowlist")
    allowed_paths = allowlist["allowedPaths"]
    if any(not isinstance(value, str) for value in allowed_paths):
        raise ValueError("invalid allowlist path")
    declared_target = allowlist.get("target")
    if declared_target is not None and (not isinstance(declared_target, dict)
            or declared_target.get("commit") != lock["libreCAD"]["commit"]
            or declared_target.get("repository") != lock["libreCAD"].get("repository")):
        raise ValueError("adaptation allowlist target disagrees with committed lock")
    adapted = {}
    for value in allowlist["entries"]:
        if not isinstance(value, dict) or not isinstance(value.get("path"), str) or value["path"] in adapted:
            raise ValueError("invalid or duplicate adaptation entry")
        adapted[value["path"]] = value
    # A matching Git object ID means identical target/candidate bytes; SHA-256
    # is needed only for the committed allowlist's adaptation digest.
    changed = [path for path in candidate.keys() & targets.keys()
               if candidate[path]["blob"] != targets[path]["blob"]]
    changed = set(changed)
    reviewed_records = allowlist.get("standaloneOnly", [])
    reviewed_paths = {item.get("path") for item in reviewed_records
                      if isinstance(item, dict) and isinstance(item.get("path"), str)} if isinstance(reviewed_records, list) else set()
    hashes = blob_sha256(root, [candidate[path]["blob"] for path in changed | (reviewed_paths & candidate.keys())])
    source_info = {path: {"mode": candidate[path]["mode"], "blob": candidate[path]["blob"],
                          "sha256": hashes[candidate[path]["blob"]]}
                   for path in reviewed_paths & candidate.keys()}

    def read_committed_evidence(path):
        tree = run_git(root, "ls-tree", "-z", commit, "--", path).split(b"\0")
        rows = [row for row in tree if row]
        if len(rows) != 1:
            raise ValueError("standalone-only evidence is missing: " + path)
        metadata, found_path = rows[0].split(b"\t", 1)
        mode, kind, _ = metadata.decode("ascii").split(" ")
        if mode not in ("100644", "100755") or kind != "blob" or found_path.decode("utf-8") != path:
            raise ValueError("standalone-only evidence is not a regular file: " + path)
        return committed(root, commit, path)

    reviewed = validate_extra_sources(
        allowlist, set(targets), source_info, read_committed_evidence,
        target_commit, lock["manifest"]["sha256"], git_source_verifier(root, commit))
    orphan_adaptations = sorted(path for path, entry in adapted.items()
        if path.startswith("src/") and ("targetBlob" in entry or "adaptedSha256" in entry)
        and path not in changed)
    rows = []
    for path in sorted(candidate.keys() | targets.keys() | set(orphan_adaptations)):
        source = candidate.get(path)
        target = targets.get(path)
        entry = adapted.get(path)
        if source is None and target is None:
            status = "orphan_adaptation_only"
        elif source is None:
            status = "target_missing_from_candidate"
        elif target is None:
            status = ("extra_reviewed" if path in reviewed else
                      "extra_allowlisted" if allowed(path, allowed_paths) else "extra_unreviewed")
        elif source["blob"] == target["blob"]:
            status = "unchanged"
        elif entry is None:
            status = "changed_missing_adaptation"
        elif entry.get("targetBlob") == target["blob"] and entry.get("adaptedSha256") == hashes[source["blob"]] and isinstance(entry.get("reason"), str) and entry["reason"].strip():
            status = "changed_matching_adaptation"
        else:
            status = "changed_stale_adaptation"
        hints = classify(path)
        row = {"path": path, "status": status, "familyHints": sorted(hints), "hintEvidence": hints,
               "orphanAdaptation": path in orphan_adaptations}
        if source:
            row["candidateBlob"] = source["blob"]
            row["candidateMode"] = source["mode"]
            if path in changed:
                row["candidateSha256"] = hashes[source["blob"]]
        if target:
            row["targetBlob"] = target["blob"]
            row["targetMode"] = target["mode"]
            row["modeChanged"] = bool(source and source["mode"] != target["mode"])
        rows.append(row)
    counts = Counter(row["status"] for row in rows)
    issue_status = {"target_missing_from_candidate", "orphan_adaptation_only", "extra_unreviewed", "changed_missing_adaptation", "changed_stale_adaptation"}
    issues = [row for row in rows if row["status"] in issue_status or row.get("modeChanged") or row["orphanAdaptation"]]
    by_family = {}
    for row in issues:
        for family in row["familyHints"]:
            by_family.setdefault(family, []).append(row["path"])
    return {"schema": 1, "kind": "parity-source-file-triage",
            "candidateCommit": commit, "targetCommit": target_commit, "targetRepository": target_repository,
            "targetManifestSha256": lock["manifest"]["sha256"],
            "scope": "Committed source files and filename-based review hints only; not route proof, approval, or a support claim. Dirty, staged and untracked workspace files are excluded.",
            "counts": {"candidateSourceFiles": len(candidate), "targetSourceFiles": len(targets),
                       "modeChanges": sum(row.get("modeChanged", False) for row in rows),
                       "issueRows": len(issues), "orphanAdaptationPaths": len(orphan_adaptations),
                       "byStatus": dict(sorted(counts.items()))},
            "orphanAdaptations": orphan_adaptations,
            "familyCountsMayOverlap": True,
            "families": [{"hint": family, "issueCount": len(paths), "paths": paths}
                         for family, paths in sorted(by_family.items())],
            "entries": rows}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--candidate", default="HEAD", help="committed candidate revision (default: HEAD)")
    args = parser.parse_args()
    try:
        print(json.dumps(report(args.root, args.candidate), indent=2, sort_keys=True))
        return 0
    except (OSError, ValueError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        print("parity source triage: " + str(exc), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
