#!/usr/bin/env python3
"""Weekly (now nightly) read-only report on the repository, written as Markdown.

Used by .github/workflows/weekly-report.yml, which appends the output to the
run's job summary. Reads GitHub through `gh api` (GET only) and the job files
in the checkout; it never writes anything to GitHub. The logic is in
build_report(), which takes plain data (the JSON the API returns) so the tests
need no network (tests/test_weekly_report.py).

Run by hand: python3 tools/weekly_report.py   (needs gh and GH_TOKEN)
"""

import json
import os
import subprocess
import sys
from datetime import datetime, timedelta, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

sys.path.insert(0, os.path.join(HERE, "ci"))

import auto_merge  # noqa: E402  (tools/ci/auto_merge.py: which branches may be deleted)
import build_stats as numbers_of_build  # noqa: E402
import lsl_definitions_watch  # noqa: E402
import work  # noqa: E402

DAYS = 7
# GitHub gives at most 1,000 runs (10 pages of 100) for one query with created=
MAX_PAGES = 10
LISTS = ((47, "Owner test list"), (74, "Jobs list"))
# an open pull request with a change in the last day counts as a running job
JOB_HOURS = 24


def parse_time(value):
    return datetime.strptime(value, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def age_text(since, now):
    seconds = int((now - since).total_seconds())
    days, rest = divmod(max(seconds, 0), 86400)
    hours = rest // 3600
    if days:
        return "%d d %d h" % (days, hours)
    return "%d h" % hours


def merged_this_week(closed_pulls, now):
    start = now - timedelta(days=DAYS)
    found = []
    for pull in closed_pulls:
        merged = pull.get("merged_at")
        if merged and parse_time(merged) >= start:
            found.append(pull)
    return sorted(found, key=lambda p: p["number"])


def build_stats(runs, now):
    """Success rate of the Build workflow on main, and failures and reruns of all workflows."""
    start = now - timedelta(days=DAYS)
    build_total = build_ok = 0
    failed = {}
    reruns = {}
    for run in runs:
        created = run.get("created_at")
        if not created or parse_time(created) < start:
            continue
        name = run.get("name", "?")
        conclusion = run.get("conclusion")
        if name == "Build" and run.get("head_branch") == "main" and conclusion in ("success", "failure", "cancelled", "timed_out"):
            if conclusion != "cancelled":
                build_total += 1
                if conclusion == "success":
                    build_ok += 1
        if conclusion in ("failure", "timed_out"):
            failed[name] = failed.get(name, 0) + 1
        if (run.get("run_attempt") or 1) > 1:
            reruns[name] = reruns.get(name, 0) + 1
    return build_total, build_ok, failed, reruns


def list_size(body):
    lines = [l for l in (body or "").splitlines() if l.strip()]
    items = [l for l in lines if l.lstrip().startswith(("- ", "* ")) or l.lstrip()[:2].rstrip(".").isdigit()]
    return len(body or ""), len(lines), len(items)


def active_jobs(jobs):
    return [j for j in jobs if j.status == "active"]


def done_not_archived(jobs):
    """Done job files still in docs/work/: `tools/work.py archive` should have moved them."""
    return [j for j in jobs if j.status == "done"]


def running_jobs(open_pulls, now):
    """Open pull requests changed in the last JOB_HOURS hours (a running job), oldest first."""
    since = now - timedelta(hours=JOB_HOURS)
    return [p for p in sorted(open_pulls, key=lambda p: p["number"])
            if p.get("updated_at") and parse_time(p["updated_at"]) >= since]


def branch_lines(branch_data, repo):
    """Report lines for the branches besides main, from auto_merge.read_branches() data."""
    if branch_data is None:
        return ["- Could not be read."]
    branches, open_prs, closed = branch_data
    delete, keep = auto_merge.branches_to_delete(repo, branches, open_prs, closed)
    out = []
    look = [(n, r) for n, r in keep if r != "open pull request"]
    out.append("- %d with an open pull request." % (len(keep) - len(look)))
    if delete:
        out.append("- Auto-merge deletes these on its next run (merged, nothing after): %s."
                   % ", ".join("`%s`" % n for n, _ in delete))
    if look:
        out.append("- **Look at these** (kept, never deleted automatically):")
        out.extend("  - `%s`: %s" % (n, r) for n, r in look)
    else:
        out.append("- No branch without an open pull request is left over.")
    return out


def counts(mapping):
    if not mapping:
        return "none"
    return ", ".join("%s %d" % (k, mapping[k]) for k in sorted(mapping))


def build_report(closed_pulls, open_pulls, runs, issues, jobs, now, numbers=None, definitions=None,
                 branch_data=None, repo=""):
    out = ["# Weekly report", "", "Read %s UTC, covering the last %d days." % (now.strftime("%Y-%m-%d %H:%M"), DAYS), ""]
    merged = merged_this_week(closed_pulls, now)
    out.append("## Merged pull requests (%d)" % len(merged))
    out.append("")
    out.extend(["- #%d %s" % (p["number"], p["title"]) for p in merged] or ["- none"])
    out.append("")
    out.append("## Open pull requests (%d)" % len(open_pulls))
    out.append("")
    rows = []
    for pull in sorted(open_pulls, key=lambda p: p["created_at"]):
        kind = "draft" if pull.get("draft") else "ready"
        rows.append("- #%d %s (%s, open %s)" % (pull["number"], pull["title"], kind, age_text(parse_time(pull["created_at"]), now)))
    out.extend(rows or ["- none"])
    out.append("")
    running = running_jobs(open_pulls, now)
    out.append("## Jobs running (%d: open pull requests changed in the last %d hours)" % (len(running), JOB_HOURS))
    out.append("")
    out.extend(["- #%d %s" % (p["number"], p["title"]) for p in running] or ["- none"])
    out.append("")
    out.append("## Branches besides main")
    out.append("")
    out.extend(branch_lines(branch_data, repo))
    out.append("")
    total, ok, failed, reruns = build_stats(runs, now)
    out.append("## Build on main")
    out.append("")
    if total:
        out.append("- %d of %d runs succeeded (%d%%)." % (ok, total, round(100 * ok / total)))
    else:
        out.append("- No finished Build runs on main this week.")
    out.append("")
    out.append("## Build time, cache and wasted minutes")
    out.append("")
    if numbers is None:
        out.append("- Could not be read.")
    else:
        out.extend(numbers_of_build.report_lines(numbers))
    out.append("")
    out.append("## Failed or flaky checks")
    out.append("")
    out.append("- Failed workflow runs: %s." % counts(failed))
    out.append("- Runs that needed a rerun: %s." % counts(reruns))
    out.append("")
    out.append("## Lists")
    out.append("")
    for number, title in LISTS:
        body = issues.get(number)
        if body is None:
            out.append("- Issue %d (%s): could not be read." % (number, title))
        else:
            chars, lines, items = list_size(body)
            out.append("- Issue %d (%s): %d lines, %d list entries, %d characters." % (number, title, lines, items, chars))
    out.append("")
    active = active_jobs(jobs)
    out.append("## Job files still active (%d)" % len(active))
    out.append("")
    out.extend(["- %s (pull request %s)" % (j.branch, j.pull_request or "none") for j in active] or ["- none"])
    out.append("")
    stale = done_not_archived(jobs)
    out.append("## Done job files not archived (%d)" % len(stale))
    out.append("")
    if stale:
        out.append("- The next job's `python3 tools/work.py archive` moves them when their pull request is merged:")
    out.extend(["- %s (pull request %s)" % (j.branch, j.pull_request or "none") for j in stale] or ["- none"])
    out.append("")
    # item 7 of the 6 Dec script checker list: has Linden Lab changed the LSL functions since our copy?
    out.append("## Linden's LSL definitions (script checker)")
    out.append("")
    out.extend(definitions or ["- Not checked."])
    out.append("")
    return "\n".join(out)


# ----------------------------------------------------------------- GitHub (GET only)


def gh_json(path):
    result = subprocess.run(["gh", "api", path], capture_output=True, text=True, check=True)
    return json.loads(result.stdout)


def all_runs(path, max_pages=MAX_PAGES):
    """Every workflow run of a runs query, 100 per page, at most max_pages pages."""
    runs = []
    for page in range(1, max_pages + 1):
        batch = gh_json("%s&per_page=100&page=%d" % (path, page)).get("workflow_runs", [])
        runs.extend(batch)
        if len(batch) < 100:
            break
    return runs


def merge_runs(*lists):
    """One list of runs, each run (by id) once."""
    seen = {}
    for runs in lists:
        for run in runs:
            seen.setdefault(run.get("id"), run)
    return list(seen.values())


def gather(slug, now):
    base = "repos/%s/" % slug
    closed = gh_json(base + "pulls?state=closed&sort=updated&direction=desc&per_page=100")
    opened = gh_json(base + "pulls?state=open&per_page=100")
    # not one page of all runs: Watch and Auto-merge start hundreds of runs a day, so the newest
    # 100 covered only the last hours (issue 580). The failed runs of every workflow, plus every
    # Build run (the success rate on main and the reruns), page by page and one day per query,
    # because GitHub returns at most 1,000 runs for a query with created=.
    runs = []
    for day in range(DAYS + 1):
        created = "created=%s" % (now - timedelta(days=day)).strftime("%Y-%m-%d")
        runs += all_runs(base + "actions/runs?status=failure&" + created)
        runs += all_runs(base + "actions/runs?status=timed_out&" + created)
        runs += all_runs(base + "actions/workflows/build.yml/runs?" + created)
    runs = merge_runs(runs)
    issues = {}
    for number, _ in LISTS:
        try:
            issues[number] = gh_json(base + "issues/%d" % number).get("body") or ""
        except (subprocess.CalledProcessError, ValueError):
            issues[number] = None
    return closed, opened, runs, issues


def main():
    now = datetime.now(timezone.utc).replace(microsecond=0)
    slug = work.repo_slug()
    closed, opened, runs, issues = gather(slug, now)
    try:
        numbers = numbers_of_build.build_numbers(runs, lambda path: gh_json("repos/%s/%s" % (slug, path)), now)
    except Exception as e:  # the rest of the report is still worth reading
        print("build numbers not available: %s" % e, file=sys.stderr)
        numbers = None
    root = os.path.join(HERE, "..")
    definitions = lsl_definitions_watch.report()   # never raises for a network problem
    branch_data = auto_merge.read_branches(slug)   # GET only; None when it cannot be read
    print(build_report(closed, opened, runs, issues, work.local_jobs(root), now, numbers, definitions,
                       branch_data, slug))
    return 0


if __name__ == "__main__":
    sys.exit(main())
