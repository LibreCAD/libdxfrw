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
    progress_groups = {}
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
            group = row.get("progressGroup")
            if group is not None:
                if not isinstance(group, str) or not group.strip():
                    raise ValueError("invalid progress group for " + ident)
                group_state = progress_groups.setdefault(
                    group, {"active": set(), "complete": set()})
                if status != "retired":
                    group_state["active"].add(ident)
                    if status == "complete":
                        group_state["complete"].add(ident)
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
    result["progressGroups"] = progress_groups
    return result


def summarize(current, previous):
    now = inspect(current)
    before = inspect(previous) if previous is not None else None
    result = {}
    for name in NAMES:
        cur = now[name]
        old = before[name] if before else {
            "active": set(), "complete": set(), "readiness": {}}
        total = len(cur["active"])
        old_total = len(old["active"])
        completed_delta = len(cur["complete"]) - len(old["complete"])
        current_percentage = (round(100.0 * len(cur["complete"]) / total, 1)
                              if total else None)
        previous_percentage = (round(100.0 * len(old["complete"]) / old_total, 1)
                               if old_total else None)
        result[name] = {
            "completed": len(cur["complete"]), "total": total,
            "percentage": current_percentage,
            "previousCompleted": len(old["complete"]),
            "previousTotal": old_total,
            "previousPercentage": previous_percentage,
            "completedDelta": completed_delta,
            "denominatorDelta": total - old_total,
            "percentagePointDelta": (round(current_percentage - previous_percentage, 1)
                                     if current_percentage is not None
                                     and previous_percentage is not None else None),
            "completionDeltaPointsAtCurrentDenominator": (
                round(100.0 * completed_delta / total, 1) if total else None),
            "closed": sorted(cur["complete"] - old["complete"]),
            "reopened": sorted((old["complete"] - cur["complete"]) & cur["active"]),
            "added": sorted(cur["active"] - old["active"]) if before else [],
            "retired": sorted(old["active"] - cur["active"]) if before else [],
            "readiness": cur["readiness"],
            "readinessDelta": {
                state: cur["readiness"].get(state, 0)
                - old["readiness"].get(state, 0)
                for state in ("ready", "conditional", "blocked")
            },
        }
    result["progressGroups"] = {}
    current_groups = now["progressGroups"]
    previous_groups = before["progressGroups"] if before else {}
    for group in sorted(set(current_groups) | set(previous_groups)):
        cur = current_groups.get(group, {"active": set(), "complete": set()})
        old = previous_groups.get(group, {"active": set(), "complete": set()})
        total = len(cur["active"])
        old_total = len(old["active"])
        completed_delta = len(cur["complete"]) - len(old["complete"])
        current_percentage = (round(100.0 * len(cur["complete"]) / total, 1)
                              if total else None)
        previous_percentage = (round(100.0 * len(old["complete"]) / old_total, 1)
                               if old_total else (0.0 if total else None))
        result["progressGroups"][group] = {
            "completed": len(cur["complete"]), "total": total,
            "percentage": current_percentage,
            "previousCompleted": len(old["complete"]),
            "previousTotal": old_total,
            "previousPercentage": previous_percentage,
            "completedDelta": completed_delta,
            "denominatorDelta": total - old_total,
            "percentagePointDelta": (
                round(current_percentage - previous_percentage, 1)
                if current_percentage is not None and previous_percentage is not None
                else None),
            "closed": sorted(cur["complete"] - old["complete"]),
            "reopened": sorted((old["complete"] - cur["complete"]) & cur["active"]),
            "added": sorted(cur["active"] - old["active"]) if before else [],
            "retired": sorted(old["active"] - cur["active"]) if before else [],
        }
    return result


def speed(revision):
    commits = git("rev-list", "--first-parent", "--max-count=10", revision).stdout.decode().splitlines()
    if not commits:
        return None
    times = [int(git("show", "-s", "--format=%ct", c).stdout) for c in (commits[-1], commits[0])]
    count = 0
    source_commits = []
    source_paths = set()
    for commit in commits:
        paths = git("diff-tree", "--root", "--no-commit-id", "--name-only", "-r", "-z", commit).stdout.split(b"\0")
        touched = [p for p in paths if p.startswith((b"src/", b"dwg2dxf/"))]
        if touched:
            count += 1
            source_commits.append(commit)
            source_paths.update(touched)
    seconds = times[1] - times[0]
    return {"windowCommits": len(commits), "oldest": commits[-1], "newest": commits[0],
            "sourceTouchingCommits": count,
            "sourceTouchingCommitIds": source_commits,
            "distinctSourcePathsTouched": len(source_paths),
            "elapsedSeconds": seconds if len(commits) > 1 and seconds > 0 else None,
            "interpretation": "First-parent integration cadence, not a work-effort estimate or ETA."}


def commit_details(revision):
    sha = git("rev-parse", revision).stdout.decode().strip()
    parents = git("show", "-s", "--format=%P", sha).stdout.decode().strip().split()
    subject = git("show", "-s", "--format=%s", sha).stdout.decode().strip()
    raw_paths = git("diff-tree", "--root", "--no-commit-id", "--name-only",
                    "-r", "-z", sha).stdout.split(b"\0")
    paths = sorted(path.decode(errors="replace") for path in raw_paths if path)
    source_paths = [path for path in paths
                    if path.startswith(("src/", "dwg2dxf/"))]
    plan_names = {
        "DWG_DXF_OPEN_SOURCE_PARITY_PLAN.md",
        "DWG_DXF_CODEC_GRAPH_VERSION_PLAN.md",
        "DWG_DXF_CONSUMER_3D_QUALIFICATION_SUBPLAN.md",
        "REFACTORING_IMPLEMENTATION_PLAN.md",
        "docs/research/p0-c3-iso-reader-candidate-commit-plan-2026-12-02.md",
        "docs/research/p0-c3-iso-reader-candidate-remaining-2026-12-02.md",
        "docs/research/p0-c3-iso-disabled-allocation-baseline-2026-12-02.json",
        "docs/research/subplan-implementation-slices-2026-12-01.md",
        "docs/research/subplan-slice-progress-2026-12-01.json",
        "tools/research/report_subplan_progress.py",
    }
    return {
        "revision": sha,
        "firstParent": parents[0] if parents else None,
        "subject": subject,
        "changedFiles": paths,
        "sourceFiles": source_paths,
        "planProgressFiles": [path for path in paths if path in plan_names],
    }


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
        details = commit_details(args.revision)
        report = {"revision": details["revision"],
                  "commit": details,
                  "comparison": prior_ref if previous else None,
                  "plans": summarize(current, previous), "speed": speed(args.revision)}
        first_parent_window = report["speed"]
        if first_parent_window:
            baseline_ref = first_parent_window["oldest"] + "^"
            window_baseline = read_ledger(baseline_ref)
            if window_baseline is not None:
                report["firstParentWindowProgress"] = summarize(current, window_baseline)
        if args.json:
            print(json.dumps(report, indent=2))
        else:
            parent = details["firstParent"]
            print(f"commit: {details['revision'][:12]} "
                  f"parent={parent[:12] if parent else 'none'} "
                  f"subject={details['subject']}")
            print(f"changed files: {len(details['changedFiles'])}; "
                  f"source files: {len(details['sourceFiles'])}; "
                  f"plan/progress files: {len(details['planProgressFiles'])}")
            for field in ("sourceFiles", "planProgressFiles"):
                if details[field]:
                    print(f"  {field}: {', '.join(details[field])}")
            if previous is None:
                print("Detailed slice baseline initialized; no earlier slice ledger to compare.")
            for name in NAMES:
                item = report["plans"][name]
                pct = "unavailable" if item["percentage"] is None else f"{item['percentage']:.1f}%"
                before_pct = ("unavailable" if item["previousPercentage"] is None
                              else f"{item['previousPercentage']:.1f}%")
                delta = ("unavailable" if item["percentagePointDelta"] is None
                         else f"{item['percentagePointDelta']:+.1f} pp")
                credit = ("unavailable" if item["completionDeltaPointsAtCurrentDenominator"] is None
                          else f"{item['completionDeltaPointsAtCurrentDenominator']:+.1f} pp")
                print(f"{name}: {item['completed']}/{item['total']} ({pct}); "
                      f"commit delta={item['completedDelta']:+d} slices, "
                      f"{before_pct} -> {pct} ({delta} net; {credit} from slice delta), "
                      f"denominator {item['denominatorDelta']:+d}; "
                      f"closed={len(item['closed'])}, reopened={len(item['reopened'])}; "
                      f"readiness={item['readiness']}")
                for field in ("closed", "reopened", "added", "retired"):
                    if item[field]:
                        print(f"  {field}: {', '.join(item[field])}")
            for group, item in report["plans"]["progressGroups"].items():
                pct = "unavailable" if item["percentage"] is None else f"{item['percentage']:.1f}%"
                before_pct = ("unavailable" if item["previousPercentage"] is None
                              else f"{item['previousPercentage']:.1f}%")
                delta = ("unavailable" if item["percentagePointDelta"] is None
                         else f"{item['percentagePointDelta']:+.1f} pp")
                print(f"subplan {group}: {item['completed']}/{item['total']} ({pct}); "
                      f"commit delta={item['completedDelta']:+d} slices, "
                      f"{before_pct} -> {pct} ({delta}); "
                      f"denominator {item['denominatorDelta']:+d}; "
                      f"closed={len(item['closed'])}, reopened={len(item['reopened'])}")
                for field in ("closed", "reopened", "added", "retired"):
                    if item[field]:
                        print(f"  {field}: {', '.join(item[field])}")
            sample = report["speed"]
            if sample:
                duration = sample["elapsedSeconds"]
                print(f"speed: {sample['oldest'][:9]}..{sample['newest'][:9]}, "
                      f"{sample['sourceTouchingCommits']}/{sample['windowCommits']} "
                      f"source-touching commits across {sample['distinctSourcePathsTouched']} paths, "
                      + (f"{duration} seconds" if duration is not None
                         else "elapsed time unavailable"))
                if report.get("firstParentWindowProgress"):
                    for name in NAMES:
                        item = report["firstParentWindowProgress"][name]
                        print(f"  {name} slices closed in window: {item['completedDelta']:+d}")
        return 0
    except (ValueError, KeyError, TypeError, json.JSONDecodeError) as error:
        print("progress report: " + str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
