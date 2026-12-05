#!/usr/bin/env python3
"""Report evidence-backed sub-plan progress for a commit and its first parent."""

import argparse
from collections import deque
import json
import subprocess
import sys
from pathlib import Path

LEDGER = "docs/research/subplan-slice-progress-2026-12-01.json"
NAMES = ("codec", "consumer_3d_qualification", "refactoring_api", "cybersecurity")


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
        rows = ledger.get("plans", {}).get(name, [])
        active, complete, readiness, readiness_ids, retired = set(), set(), {}, {}, {}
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
                    group, {"active": set(), "complete": set(),
                            "readiness": {}, "readinessIds": {}})
                if status != "retired":
                    group_state["active"].add(ident)
                    if status == "complete":
                        group_state["complete"].add(ident)
                    else:
                        state = row["readiness"]
                        group_state["readiness"][state] = (
                            group_state["readiness"].get(state, 0) + 1)
                        group_state["readinessIds"].setdefault(state, []).append(ident)
            if status == "retired":
                replacements = row.get("supersededBy")
                if (not isinstance(replacements, list) or not replacements
                        or any(not isinstance(item, str) or not item.strip()
                               for item in replacements)
                        or len(set(replacements)) != len(replacements)):
                    raise ValueError("retired slice has invalid replacements: " + ident)
                retired[ident] = replacements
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
                readiness_ids.setdefault(state, []).append(ident)
        by_id = {row["id"]: row for row in rows}
        for ident, replacements in retired.items():
            if (not set(replacements).issubset(by_id)
                    or any(by_id[replacement]["parent"] != by_id[ident]["parent"]
                           for replacement in replacements)):
                raise ValueError("missing or cross-parent replacement for " + ident)
        # A retired record keeps its direct replacement history. A replacement
        # may itself be retired by a later split, but every chain must end in
        # active slices; a self-reference or cycle cannot preserve scope.
        outstanding = {ident: sum(item in retired for item in replacements)
                       for ident, replacements in retired.items()}
        dependents = {ident: [] for ident in retired}
        for ident, replacements in retired.items():
            for item in replacements:
                if item in retired:
                    dependents[item].append(ident)
        leaves = deque(ident for ident, count in outstanding.items() if count == 0)
        while leaves:
            for parent in dependents[leaves.popleft()]:
                outstanding[parent] -= 1
                if outstanding[parent] == 0:
                    leaves.append(parent)
        cyclic = sorted(ident for ident, count in outstanding.items() if count)
        if cyclic:
            raise ValueError("cyclic retired slice replacement lineage: " + ", ".join(cyclic))
        result[name] = {"active": active, "complete": complete,
                        "allIds": set(by_id), "retired": retired,
                        "readiness": readiness,
                        "readinessIds": readiness_ids}
    result["progressGroups"] = progress_groups
    return result


def completion_metrics(completed, total, previous_completed, previous_total, *,
                       retired_completed=0, membership_delta=0):
    """Attribute ratio changes to earned work, scope, and group transfers."""
    current_ratio = 100.0 * completed / total if total else None
    previous_ratio = (100.0 * previous_completed / previous_total
                      if previous_total else None)
    earned_units = completed - previous_completed + retired_completed - membership_delta
    earned_exact = 100.0 * earned_units / total if total else None
    retirement_exact = 100.0 * (-retired_completed) / total if total else None
    membership_exact = 100.0 * membership_delta / total if total else None
    # Changing the denominator at the previous count isolates scope from
    # changes to the numerator at the new denominator.
    comparison_denominator = total * previous_total
    scope_exact = (100.0 * (previous_completed * (previous_total - total)) /
                   comparison_denominator if comparison_denominator else None)
    ratio_delta_exact = (100.0 * (completed * previous_total - previous_completed * total) /
                         comparison_denominator if comparison_denominator else None)
    current_display = round(current_ratio, 1) if current_ratio is not None else None
    previous_display = round(previous_ratio, 1) if previous_ratio is not None else None
    return {
        "remaining": total - completed,
        "previousRemaining": previous_total - previous_completed,
        "earnedCompletedDelta": earned_units,
        "percentage": current_display,
        "percentageExact": round(current_ratio, 6) if current_ratio is not None else None,
        "previousPercentage": previous_display,
        "previousPercentageExact": round(previous_ratio, 6)
            if previous_ratio is not None else None,
        "percentagePointDelta": round(ratio_delta_exact, 1)
            if ratio_delta_exact is not None else None,
        "percentagePointDeltaExact": round(ratio_delta_exact, 6)
            if ratio_delta_exact is not None else None,
        "displayedPercentagePointDelta": (
            round(current_display - previous_display, 1)
            if current_display is not None and previous_display is not None
            else None),
        "earnedProgressRatePercentage": round(earned_exact, 1)
            if earned_exact is not None else None,
        "earnedProgressRateExactPercentage": round(earned_exact, 6)
            if earned_exact is not None else None,
        "completionDeltaPointsAtCurrentDenominator": round(earned_exact, 1)
            if earned_exact is not None else None,
        "scopeEffectPercentagePoints": round(scope_exact, 1)
            if scope_exact is not None else None,
        "scopeEffectExactPercentagePoints": round(scope_exact, 6)
            if scope_exact is not None else None,
        "retiredCompletionEffectExactPercentagePoints": round(retirement_exact, 6)
            if retirement_exact is not None else None,
        "membershipCompletedDelta": membership_delta,
        "membershipEffectExactPercentagePoints": round(membership_exact, 6)
            if membership_exact is not None else None,
        "membershipEffectPercentagePoints": round(membership_exact, 1)
            if membership_exact is not None else None,
    }


def summarize(current, previous):
    if previous is None:
        raise ValueError("comparison ledger missing; completion deltas are unavailable")
    now = inspect(current)
    before = inspect(previous)
    current_owners = {ident: name for name in NAMES for ident in now[name]["allIds"]}
    previous_owners = {ident: name for name in NAMES for ident in before[name]["allIds"]}
    deleted = sorted(previous_owners.keys() - current_owners.keys())
    if deleted:
        raise ValueError("prior slice IDs removed from ledger; preserve their records "
                         "and retire them explicitly: " + ", ".join(deleted))
    moved_plans = sorted(ident for ident in previous_owners.keys()
                         if current_owners[ident] != previous_owners[ident])
    if moved_plans:
        raise ValueError("slice moved between plans; explicit reconciliation "
                         "is required: " + ", ".join(moved_plans))
    for name in NAMES:
        for ident, replacements in before[name]["retired"].items():
            if ident not in now[name]["retired"]:
                raise ValueError("retired slice reactivated; explicit reconciliation "
                                 "is required: " + ident)
            if now[name]["retired"][ident] != replacements:
                raise ValueError("retired slice replacement history changed; "
                                 "explicit reconciliation is required: " + ident)
    result = {}
    for name in NAMES:
        cur = now[name]
        old = before[name] if before else {
            "active": set(), "complete": set(), "readiness": {}}
        total = len(cur["active"])
        old_total = len(old["active"])
        completed_delta = len(cur["complete"]) - len(old["complete"])
        retired_completed = sorted(old["complete"] - cur["active"])
        result[name] = {
            "completed": len(cur["complete"]), "total": total,
            "previousCompleted": len(old["complete"]),
            "previousTotal": old_total,
            "completedDelta": completed_delta,
            "denominatorDelta": total - old_total,
            **completion_metrics(len(cur["complete"]), total,
                                 len(old["complete"]), old_total,
                                 retired_completed=len(retired_completed)),
            "closed": sorted(cur["complete"] - old["complete"]),
            "reopened": sorted((old["complete"] - cur["complete"]) & cur["active"]),
            "retiredCompleted": retired_completed,
            "added": sorted(cur["active"] - old["active"]) if before else [],
            "retired": sorted(old["active"] - cur["active"]) if before else [],
            "readiness": cur["readiness"],
            "readinessIds": {state: sorted(cur["readinessIds"].get(state, []))
                             for state in ("ready", "conditional", "blocked")},
            "readinessDelta": {
                state: cur["readiness"].get(state, 0)
                - old["readiness"].get(state, 0)
                for state in ("ready", "conditional", "blocked")
            },
        }
    result["progressGroups"] = {}
    current_groups = now["progressGroups"]
    previous_groups = before["progressGroups"] if before else {}
    all_current_active = set().union(*(now[name]["active"] for name in NAMES))
    all_previous_active = set().union(*(before[name]["active"] for name in NAMES))
    all_current_complete = set().union(*(now[name]["complete"] for name in NAMES))
    all_previous_complete = set().union(*(before[name]["complete"] for name in NAMES))
    for group in sorted(set(current_groups) | set(previous_groups)):
        empty_group = {"active": set(), "complete": set(), "readiness": {},
                       "readinessIds": {}}
        cur = current_groups.get(group, empty_group)
        old = previous_groups.get(group, empty_group)
        total = len(cur["active"])
        old_total = len(old["active"])
        completed_delta = len(cur["complete"]) - len(old["complete"])
        entered = (cur["active"] - old["active"]) & all_previous_active
        exited = (old["active"] - cur["active"]) & all_current_active
        # A complete slice moving between groups changes the group's
        # numerator without completing or reopening the underlying work.
        entered_complete = (cur["complete"] - old["complete"]) & all_previous_complete
        exited_complete = (old["complete"] - cur["complete"]) & all_current_complete
        membership_delta = len(entered_complete) - len(exited_complete)
        retired_completed = sorted(old["complete"] - all_current_active)
        result["progressGroups"][group] = {
            "completed": len(cur["complete"]), "total": total,
            "previousCompleted": len(old["complete"]),
            "previousTotal": old_total,
            "completedDelta": completed_delta,
            "denominatorDelta": total - old_total,
            **completion_metrics(len(cur["complete"]), total,
                                 len(old["complete"]), old_total,
                                 retired_completed=len(retired_completed),
                                 membership_delta=membership_delta),
            "closed": sorted(cur["complete"] - all_previous_complete),
            "reopened": sorted(old["complete"] &
                               (all_current_active - all_current_complete)),
            "retiredCompleted": retired_completed,
            "added": sorted(cur["active"] - all_previous_active),
            "retired": sorted(old["active"] - all_current_active),
            "membershipEntered": sorted(entered),
            "membershipExited": sorted(exited),
            "readiness": cur["readiness"],
            "readinessIds": {state: sorted(cur["readinessIds"].get(state, []))
                             for state in ("ready", "conditional", "blocked")},
            "readinessDelta": {
                state: cur["readiness"].get(state, 0)
                - old["readiness"].get(state, 0)
                for state in ("ready", "conditional", "blocked")
            },
        }
    return result


def changed_paths(commit):
    parents = git("show", "-s", "--format=%P", commit).stdout.decode().split()
    if parents:
        raw = git("diff-tree", "--no-commit-id", "--name-only",
                  "--no-renames", "-r", "-z", parents[0], commit).stdout
    else:
        raw = git("diff-tree", "--root", "--no-commit-id", "--name-only",
                  "--no-renames", "-r", "-z", commit).stdout
    return sorted({path.decode(errors="replace")
                   for path in raw.split(b"\0") if path})


def speed(revision):
    commits = git("rev-list", "--first-parent", "--max-count=10", revision).stdout.decode().splitlines()
    if not commits:
        return None
    times = [int(git("show", "-s", "--format=%ct", c).stdout) for c in (commits[-1], commits[0])]
    count = 0
    source_commits = []
    source_paths = set()
    for commit in commits:
        paths = changed_paths(commit)
        touched = [path for path in paths if path.startswith(("src/", "dwg2dxf/"))]
        if touched:
            count += 1
            source_commits.append(commit)
            source_paths.update(touched)
    seconds = times[1] - times[0]
    source_commit_set = set(source_commits)
    closure_counts = {
        name: {"sourceTouchingCommits": 0, "otherCommits": 0}
        for name in NAMES
    }
    missing_pairs = []
    for commit in commits:
        parents = git("show", "-s", "--format=%P", commit).stdout.decode().split()
        if not parents:
            missing_pairs.append(commit)
            continue
        current_ledger = read_ledger(commit)
        previous_ledger = read_ledger(parents[0])
        if current_ledger is None or previous_ledger is None:
            missing_pairs.append(commit)
            continue
        changes = summarize(current_ledger, previous_ledger)
        bucket = "sourceTouchingCommits" if commit in source_commit_set else "otherCommits"
        for name in NAMES:
            closure_counts[name][bucket] += len(changes[name]["closed"])
    return {"windowCommits": len(commits), "oldest": commits[-1], "newest": commits[0],
            "sourceTouchingCommits": count,
            "sourceTouchRatePercentage": round(100.0 * count / len(commits), 1),
            "sourceTouchingCommitIds": source_commits,
            "distinctSourcePathsTouched": len(source_paths),
            "elapsedSeconds": seconds if len(commits) > 1 and seconds > 0 else None,
            "elapsedHours": round(seconds / 3600.0, 2)
                if len(commits) > 1 and seconds > 0 else None,
            "sliceClosuresByCommitKind": closure_counts if not missing_pairs else None,
            "closureAttributionMissingLedgerCommits": missing_pairs,
            "interpretation": "First-parent integration cadence, not a work-effort estimate or ETA."}


def pct(value, digits=1):
    return "n/a" if value is None else f"{value:.{digits}f}%"


def points(value, digits=1):
    return "n/a" if value is None else f"{value:+.{digits}f} pp"


def ids(values):
    return ", ".join(f"`{value}`" for value in values) if values else "—"


def render_queue(ledger, revision, selection):
    state = inspect(ledger)
    names = NAMES if selection == "all" else (selection,)
    order = {"ready": 0, "conditional": 1, "blocked": 2}
    lines = [f"# Open slices at `{revision[:12]}`"]

    def cell(value):
        return " ".join(value.split()).replace("|", r"\|")

    for name in names:
        totals = state[name]
        active = len(totals["active"])
        complete = len(totals["complete"])
        percentage = 100 * complete / active if active else None
        readiness = ", ".join(f"{totals['readiness'].get(key, 0)} {key}"
                              for key in order)
        lines.extend(["", f"## {name}", "",
                      f"{complete}/{active} complete ({pct(percentage, 6)}). "
                      f"{active - complete} open ({readiness})."])
        rows = [row for row in ledger["plans"].get(name, ())
                if row["status"] == "open"]
        if not rows:
            continue
        lines.extend(["", "| Slice | State | Outcome | Next prerequisite |",
                      "|---|---|---|---|"])
        for row in sorted(rows, key=lambda item: order[item["readiness"]]):
            prerequisite = row.get("readinessReason") or row.get("dependsOn") or "—"
            lines.append(f"| `{row['id']}` | {row['readiness']} | "
                         f"{cell(row['deliverable'])} | {cell(prerequisite)} |")
    return "\n".join(lines)


def render_markdown(report):
    revision = report["revision"]
    commit_kind = report["commitKind"]
    parent = report["comparison"] or "unavailable"
    lines = [
        f"## Post-commit progress — `{revision[:12]}`",
        "",
        f"Commit `{revision}` compared with first parent `{parent}`. "
        f"This commit is **{commit_kind}**; source paths: {ids(report['sourcePaths'])}.",
        "",
        "| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for name in NAMES:
        item = report["plans"][name]
        before = (f"{item['previousCompleted']}/{item['previousTotal']} "
                  f"({pct(item['previousPercentage'])}; "
                  f"ratio {pct(item['previousPercentageExact'], 6)})")
        after = (f"{item['completed']}/{item['total']} "
                 f"({pct(item['percentage'])}; ratio {pct(item['percentageExact'], 6)})")
        lines.append(
            f"| `{name}` | {before} | {after} | "
            f"{item['previousRemaining']} → {item['remaining']} | {item['completedDelta']:+d} | "
            f"{item['earnedCompletedDelta']:+d} units, "
            f"{points(item['earnedProgressRateExactPercentage'], 6)} "
            f"(shown {points(item['earnedProgressRatePercentage'])}) | "
            f"{points(item['scopeEffectExactPercentagePoints'], 6)} "
            f"(denominator {item['denominatorDelta']:+d}) | "
            f"{points(item['retiredCompletionEffectExactPercentagePoints'], 6)} | "
            f"{points(item['percentagePointDeltaExact'], 6)} | "
            f"{points(item['displayedPercentagePointDelta'])} |"
        )
    lines.extend([
        "",
        "Earned credit uses closures minus reopenings at the after-commit denominator. "
        "The denominator effect holds the previous completed count constant. Completed retirements "
        "and transfers between groups affect the numerator as scope changes. These effects sum "
        "to the ratio-derived net change when both ratios are defined. Rounded display change "
        "uses the displayed one-decimal percentages.",
        "",
        "### Slice and readiness detail",
    ])
    for name in NAMES:
        item = report["plans"][name]
        readiness = item["readiness"]
        delta = item["readinessDelta"]
        readiness_changes = ", ".join(
            f"{state} {readiness.get(state, 0) - delta[state]} → {readiness.get(state, 0)}"
            for state in ("ready", "conditional", "blocked"))
        lines.append(
            f"- **{name}:** {readiness_changes}; "
            f"next ready: {ids(item['readinessIds']['ready'])}."
        )
        if item["readinessIds"]["blocked"]:
            lines.append(f"  - Blocked: {ids(item['readinessIds']['blocked'])}.")
        for field in ("closed", "reopened", "retiredCompleted", "added", "retired"):
            if item[field]:
                lines.append(f"  - {field}: {ids(item[field])}.")
    groups = report["plans"]["progressGroups"]
    if groups:
        lines.extend(["", "### Scoped sub-plan percentages"])
        for group, item in groups.items():
            before = (f"{item['previousCompleted']}/{item['previousTotal']} "
                      f"({pct(item['previousPercentage'])}; "
                      f"ratio {pct(item['previousPercentageExact'], 6)})")
            after = (f"{item['completed']}/{item['total']} "
                     f"({pct(item['percentage'])}; ratio {pct(item['percentageExact'], 6)})")
            readiness = item["readiness"]
            lines.append(
                f"- **{group}:** {before} → {after}; {item['completedDelta']:+d} units; "
                f"open {item['previousRemaining']} → {item['remaining']}; "
                f"earned {points(item['earnedProgressRateExactPercentage'], 6)} "
                f"(shown {points(item['earnedProgressRatePercentage'])}); "
                f"membership effect {points(item['membershipEffectExactPercentagePoints'], 6)}; "
                f"scope effect {points(item['scopeEffectExactPercentagePoints'], 6)}; "
                f"completed retirements {points(item['retiredCompletionEffectExactPercentagePoints'], 6)}; "
                f"ratio change {points(item['percentagePointDeltaExact'], 6)}; "
                f"display change {points(item['displayedPercentagePointDelta'])}; "
                f"denominator {item['denominatorDelta']:+d}; readiness "
                f"{readiness.get('ready', 0)}/{readiness.get('conditional', 0)}/"
                f"{readiness.get('blocked', 0)}."
            )
            for field in ("closed", "reopened", "retiredCompleted", "added", "retired",
                          "membershipEntered", "membershipExited"):
                if item[field]:
                    lines.append(f"  - {field}: {ids(item[field])}.")
    sample = report["speed"]
    if sample:
        lines.extend([
            "",
            "### Implementation speed",
            f"First-parent window `{sample['oldest'][:12]}..{sample['newest'][:12]}`: "
            f"{sample['sourceTouchingCommits']}/{sample['windowCommits']} commits "
            f"({sample['sourceTouchRatePercentage']:.1f}%) touched `src/` or `dwg2dxf/`; "
            f"{sample['distinctSourcePathsTouched']} distinct source paths; "
                + (f"{sample['elapsedSeconds']} seconds elapsed."
               if sample["elapsedSeconds"] is not None else "elapsed time unavailable."),
        ])
        path_word = "path" if sample["distinctSourcePathsTouched"] == 1 else "paths"
        lines[-1] = lines[-1].replace(
            f"{sample['distinctSourcePathsTouched']} distinct source paths;",
            f"{sample['distinctSourcePathsTouched']} distinct source {path_word};")
        for name in NAMES:
            item = report.get("firstParentWindowProgress", {}).get(name)
            kinds = (sample["sliceClosuresByCommitKind"] or {}).get(name, {})
            window_closed = item["completedDelta"] if item else None
            lines.append(
                f"- **{name}:** {window_closed:+d} net completed units in the window; "
                f"closures in source-changing commits {kinds['sourceTouchingCommits']}, "
                f"other commits {kinds['otherCommits']}."
                if window_closed is not None and not sample["closureAttributionMissingLedgerCommits"] else
                f"- **{name}:** closure attribution unavailable because ledger pairs are missing in the window."
            )
        if sample["closureAttributionMissingLedgerCommits"]:
            lines.append("Missing ledger pairs for: " +
                         ids(sample["closureAttributionMissingLedgerCommits"]) + ".")
        lines.append("Cadence records observed commit activity; it is not an effort estimate or ETA.")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--revision", default="HEAD", help="commit to report (default HEAD)")
    parser.add_argument("--previous", help="comparison commit (default first parent)")
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--json", action="store_true", help="emit machine-readable JSON")
    output.add_argument("--markdown", action="store_true",
                        help="emit a copy-ready post-commit checkpoint")
    output.add_argument("--queue", nargs="?", const="all", choices=("all", *NAMES),
                        help="show only open slices at the named commit, optionally by plan")
    args = parser.parse_args()
    if args.queue and args.previous:
        parser.error("--queue does not accept --previous")
    try:
        revision = git("rev-parse", "--verify", args.revision + "^{commit}").stdout.decode().strip()
        current = read_ledger(revision)
        if args.queue:
            print(render_queue(current, revision, args.queue))
            return 0
        parents = git("show", "-s", "--format=%P", revision).stdout.decode().split()
        if not parents:
            raise ValueError("commit has no first parent; completion deltas are unavailable")
        prior_ref = args.previous or parents[0]
        resolved_prior = git("rev-parse", "--verify", prior_ref + "^{commit}").stdout.decode().strip()
        if resolved_prior != parents[0]:
            raise ValueError("--previous must identify the commit's first parent")
        previous = read_ledger(resolved_prior)
        if previous is None:
            raise ValueError("first-parent ledger missing; completion deltas are unavailable")
        comparison = resolved_prior
        source_paths = [path for path in changed_paths(revision)
                        if path.startswith(("src/", "dwg2dxf/"))]
        report = {"revision": revision,
                  "comparison": comparison,
                  "commitKind": "source-changing" if source_paths else "non-source",
                  "sourcePaths": source_paths,
                  "plans": summarize(current, previous), "speed": speed(revision)}
        first_parent_window = report["speed"]
        if first_parent_window:
            baseline_ref = first_parent_window["oldest"] + "^"
            oldest_parents = git("show", "-s", "--format=%P", first_parent_window["oldest"]).stdout.decode().split()
            window_baseline = read_ledger(baseline_ref) if oldest_parents else None
            if window_baseline is not None:
                report["firstParentWindowProgress"] = summarize(current, window_baseline)
        if args.json:
            print(json.dumps(report, indent=2))
        elif args.markdown:
            print(render_markdown(report))
        else:
            if previous is None:
                print("Detailed slice baseline initialized; no earlier slice ledger to compare.")
            for name in NAMES:
                item = report["plans"][name]
                pct = "unavailable" if item["percentage"] is None else f"{item['percentage']:.1f}%"
                before_pct = ("unavailable" if item["previousPercentage"] is None
                              else f"{item['previousPercentage']:.1f}%")
                delta = ("unavailable" if item["percentagePointDeltaExact"] is None
                         else f"{item['percentagePointDeltaExact']:+.6f} pp ratio / "
                              f"{item['displayedPercentagePointDelta']:+.1f} pp display")
                credit = ("unavailable" if item["completionDeltaPointsAtCurrentDenominator"] is None
                          else f"{item['completionDeltaPointsAtCurrentDenominator']:+.1f} pp")
                readiness = ", ".join(
                    f"{state} "
                    f"{item['readiness'].get(state, 0) - item['readinessDelta'][state]}"
                    f" -> {item['readiness'].get(state, 0)} "
                    f"({item['readinessDelta'][state]:+d})"
                    for state in ("ready", "conditional", "blocked")
                )
                earned_rate = item["earnedProgressRatePercentage"]
                earned = ("unavailable" if earned_rate is None
                          else f"{earned_rate:+.1f}% newly earned")
                print(f"{name}: {item['completed']}/{item['total']} ({pct}); "
                      f"{item['remaining']} open, {item['completedDelta']:+d} completed count, "
                      f"{item['earnedCompletedDelta']:+d} earned slices; "
                      f"{before_pct} -> {pct} ({delta}; {earned}, {credit} earned pp), "
                      f"denominator {item['denominatorDelta']:+d}; "
                      f"closed={len(item['closed'])}, reopened={len(item['reopened'])}; "
                      f"readiness ready/conditional/blocked={readiness}")
                ready_ids = item["readinessIds"]["ready"]
                if ready_ids:
                    shown = ", ".join(ready_ids[:5])
                    suffix = f", … +{len(ready_ids) - 5}" if len(ready_ids) > 5 else ""
                    print(f"  next ready slice IDs ({len(ready_ids)}): {shown}{suffix}")
                for field in ("closed", "reopened", "retiredCompleted", "added", "retired"):
                    if item[field]:
                        print(f"  {field}: {', '.join(item[field])}")
            for group, item in report["plans"]["progressGroups"].items():
                pct = "unavailable" if item["percentage"] is None else f"{item['percentage']:.1f}%"
                before_pct = ("unavailable" if item["previousPercentage"] is None
                              else f"{item['previousPercentage']:.1f}%")
                delta = ("unavailable" if item["percentagePointDeltaExact"] is None
                         else f"{item['percentagePointDeltaExact']:+.6f} pp ratio / "
                              f"{item['displayedPercentagePointDelta']:+.1f} pp display")
                earned_rate = item["earnedProgressRatePercentage"]
                earned = ("unavailable" if earned_rate is None
                          else f"{earned_rate:+.1f}% newly earned")
                print(f"subplan {group}: {item['completed']}/{item['total']} ({pct}); "
                      f"commit delta={item['completedDelta']:+d} slices, "
                      f"{before_pct} -> {pct} ({delta}; {earned}); "
                      f"membership delta={item['membershipCompletedDelta']:+d} complete slices; "
                      f"denominator {item['denominatorDelta']:+d}; "
                      f"closed={len(item['closed'])}, reopened={len(item['reopened'])}; "
                      f"readiness ready/conditional/blocked={item['readiness'].get('ready', 0)}/"
                      f"{item['readiness'].get('conditional', 0)}/"
                      f"{item['readiness'].get('blocked', 0)}")
                ready_ids = item["readinessIds"]["ready"]
                if ready_ids:
                    print("  next ready child IDs: " + ", ".join(ready_ids))
                for field in ("closed", "reopened", "retiredCompleted", "added", "retired",
                              "membershipEntered", "membershipExited"):
                    if item[field]:
                        print(f"  {field}: {', '.join(item[field])}")
            sample = report["speed"]
            if sample:
                duration = sample["elapsedSeconds"]
                path_word = "path" if sample["distinctSourcePathsTouched"] == 1 else "paths"
                print(f"speed: {sample['oldest'][:9]}..{sample['newest'][:9]}, "
                      f"{sample['sourceTouchingCommits']}/{sample['windowCommits']} "
                      f"source-touching commits ({sample['sourceTouchRatePercentage']:.1f}%) across "
                      f"{sample['distinctSourcePathsTouched']} {path_word}, "
                      + (f"{duration} seconds" if duration is not None
                         else "elapsed time unavailable"))
                if (report.get("firstParentWindowProgress") and
                        not sample["closureAttributionMissingLedgerCommits"]):
                    for name in NAMES:
                        item = report["firstParentWindowProgress"][name]
                        kinds = sample["sliceClosuresByCommitKind"][name]
                        print(f"  {name} net completed count in window: {item['completedDelta']:+d}; "
                              f"source-changing commits={kinds['sourceTouchingCommits']}, "
                              f"other commits={kinds['otherCommits']}")
                else:
                    print("  closure attribution unavailable: ledger pairs missing in window")
        return 0
    except (ValueError, KeyError, TypeError, json.JSONDecodeError) as error:
        print("progress report: " + str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
