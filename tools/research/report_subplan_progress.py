#!/usr/bin/env python3
"""Report evidence-backed sub-plan progress for a commit and its first parent."""

import argparse
import json
import subprocess
import sys
from pathlib import Path

LEDGER = "docs/research/subplan-slice-progress-2026-12-01.json"
NAMES = ("codec", "consumer_3d_qualification", "refactoring_api")


def git(*args, check=True):
    result = subprocess.run(["git", *args], stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, check=False)
    if check and result.returncode:
        raise ValueError(result.stderr.decode(errors="replace").strip())
    return result


def read_ledger(revision):
    if git("rev-parse", "--verify", revision + "^{commit}", check=False).returncode:
        raise ValueError("invalid commit: " + revision)
    result = git("show", revision + ":" + LEDGER, check=False)
    if result.returncode:
        return None
    return json.loads(result.stdout)


def inspect(ledger):
    if not ledger or ledger.get("schema") != "libdxfrw-subplan-slice-progress-v1":
        raise ValueError("missing or unsupported slice ledger")
    result = {}
    seen = set()
    for name in NAMES:
        rows = ledger["plans"][name]
        active, complete, readiness, retired = set(), set(), {}, {}
        for row in rows:
            ident = row["id"]
            if ident in seen:
                raise ValueError("duplicate slice ID: " + ident)
            seen.add(ident)
            status = row["status"]
            if status not in ("open", "complete", "retired"):
                raise ValueError("invalid status for " + ident)
            if status == "retired":
                if not row.get("supersededBy"):
                    raise ValueError("retired slice lacks replacements: " + ident)
                retired[ident] = row["supersededBy"]
                continue
            active.add(ident)
            if status == "complete":
                if (not row.get("evidence") or any(
                        not isinstance(e, str) or not e.strip() for e in row["evidence"])):
                    raise ValueError("completed slice lacks evidence: " + ident)
                complete.add(ident)
            else:
                state = row["readiness"]
                if state not in ("ready", "conditional", "blocked"):
                    raise ValueError("invalid readiness for " + ident)
                readiness[state] = readiness.get(state, 0) + 1
        by_id = {row["id"]: row for row in rows}
        for ident, replacements in retired.items():
            if (not set(replacements).issubset(by_id)
                    or any(by_id[replacement]["parent"] != by_id[ident]["parent"]
                           for replacement in replacements)):
                raise ValueError("missing or cross-parent replacement for " + ident)
        result[name] = {"active": active, "complete": complete,
                        "readiness": readiness}
    return result


def summarize(current, previous):
    now = inspect(current)
    before = inspect(previous) if previous is not None else None
    result = {}
    for name in NAMES:
        cur = now[name]
        old = before[name] if before else {"active": set(), "complete": set()}
        total = len(cur["active"])
        result[name] = {
            "completed": len(cur["complete"]), "total": total,
            "percentage": round(100.0 * len(cur["complete"]) / total, 1) if total else None,
            "closed": sorted(cur["complete"] - old["complete"]),
            "reopened": sorted((old["complete"] - cur["complete"]) & cur["active"]),
            "added": sorted(cur["active"] - old["active"]) if before else [],
            "retired": sorted(old["active"] - cur["active"]) if before else [],
            "readiness": cur["readiness"],
        }
    return result


def speed(revision):
    commits = git("rev-list", "--first-parent", "--max-count=10", revision).stdout.decode().splitlines()
    if not commits:
        return None
    times = [int(git("show", "-s", "--format=%ct", c).stdout) for c in (commits[-1], commits[0])]
    count = 0
    for commit in commits:
        paths = git("diff-tree", "--root", "--no-commit-id", "--name-only", "-r", "-z", commit).stdout.split(b"\0")
        count += any(p.startswith((b"src/", b"dwg2dxf/")) for p in paths)
    seconds = times[1] - times[0]
    return {"oldest": commits[-1], "newest": commits[0], "sourceTouchingCommits": count,
            "elapsedSeconds": seconds if len(commits) > 1 and seconds > 0 else None}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--revision", default="HEAD", help="commit to report (default HEAD)")
    parser.add_argument("--previous", help="comparison commit (default first parent)")
    parser.add_argument("--json", action="store_true", help="emit machine-readable JSON")
    args = parser.parse_args()
    try:
        current = read_ledger(args.revision)
        prior_ref = args.previous or args.revision + "^"
        previous = read_ledger(prior_ref)
        report = {"revision": git("rev-parse", args.revision).stdout.decode().strip(),
                  "comparison": prior_ref if previous else None,
                  "plans": summarize(current, previous), "speed": speed(args.revision)}
        if args.json:
            print(json.dumps(report, indent=2))
        else:
            if previous is None:
                print("Detailed slice baseline initialized; no earlier slice ledger to compare.")
            for name, item in report["plans"].items():
                pct = "unavailable" if item["percentage"] is None else f"{item['percentage']:.1f}%"
                print(f"{name}: {item['completed']}/{item['total']} ({pct}); "
                      f"closed={len(item['closed'])}, reopened={len(item['reopened'])}; "
                      f"readiness={item['readiness']}")
                for field in ("closed", "reopened", "added", "retired"):
                    if item[field]:
                        print(f"  {field}: {', '.join(item[field])}")
            sample = report["speed"]
            if sample:
                duration = sample["elapsedSeconds"]
                print(f"speed: {sample['oldest'][:9]}..{sample['newest'][:9]}, "
                      f"{sample['sourceTouchingCommits']} source-touching commits, "
                      + (f"{duration} seconds" if duration is not None else "elapsed time unavailable"))
        return 0
    except (ValueError, KeyError, TypeError, json.JSONDecodeError) as error:
        print("progress report: " + str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
