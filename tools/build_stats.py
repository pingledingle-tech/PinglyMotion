#!/usr/bin/env python3
"""Numbers about the build, shared by the weekly report and the homepage.

Only build numbers: minutes, counts and sizes. No names, no people. The
functions take plain data (the JSON GitHub returns) so the tests need no network
(tests/test_build_stats.py). Reading GitHub is done by the caller, which passes
a function `get(path)` that returns the JSON for a path below the repository
(for example "actions/runs/123/jobs?per_page=100"). That is how the weekly
report (the gh command) and the homepage builder (plain HTTPS) both use it.

What is counted, for the last DAYS days:
- Build time per machine: the middle value (median) of the minutes a job took
  in the Build workflow, for runs on main that succeeded. A machine is a job of
  that workflow (linux, windows, ...). The middle value is used because one slow
  day does not move it.
- Cache: how full the repository's build cache is (GitHub's limit is 10 GiB).
- Wasted minutes: the machine minutes of Build runs that did not finish well
  (failed, cancelled, timed out), on any branch.
"""

from datetime import datetime, timezone

DAYS = 7
CACHE_LIMIT_BYTES = 10 * 1024 ** 3  # GitHub's default limit for one repository
MAX_SUCCESS_RUNS = 20  # newest successful runs on main whose jobs are read
MAX_WASTED_RUNS = 40   # newest failed, cancelled or timed out runs whose jobs are read
WASTED = ("failure", "cancelled", "timed_out")


def parse_time(value):
    return datetime.strptime(value, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def median(values):
    values = sorted(values)
    if not values:
        return None
    mid = len(values) // 2
    return values[mid] if len(values) % 2 else (values[mid - 1] + values[mid]) / 2


def job_minutes(job):
    """Minutes a finished job took, or None (not finished, skipped or no times)."""
    started, completed = job.get("started_at"), job.get("completed_at")
    if not started or not completed or job.get("conclusion") in (None, "skipped"):
        return None
    return max((parse_time(completed) - parse_time(started)).total_seconds(), 0) / 60.0


def pick_runs(runs, now):
    """(successful runs on main, runs that were wasted), newest first, within the limits."""
    start = now.timestamp() - DAYS * 86400
    recent = [r for r in runs if r.get("name") == "Build" and r.get("created_at")
              and parse_time(r["created_at"]).timestamp() >= start]
    recent.sort(key=lambda r: r["created_at"], reverse=True)
    good = [r for r in recent if r.get("head_branch") == "main" and r.get("conclusion") == "success"]
    wasted = [r for r in recent if r.get("conclusion") in WASTED]
    return good[:MAX_SUCCESS_RUNS], wasted[:MAX_WASTED_RUNS]


def read_jobs(runs, get):
    """{run id: jobs} for the runs; a run whose jobs cannot be read is left out."""
    found = {}
    for run in runs:
        try:
            found[run["id"]] = get("actions/runs/%d/jobs?filter=latest&per_page=100" % run["id"]).get("jobs", [])
        except Exception:  # one unreadable run must not stop the report
            continue
    return found


def read_cache(get):
    """(bytes used, number of caches), or None when GitHub does not tell."""
    try:
        data = get("actions/cache/usage")
        return int(data["active_caches_size_in_bytes"]), int(data.get("active_caches_count", 0))
    except Exception:
        return None


def build_numbers(runs, get, now):
    """The numbers as one plain dictionary (None for a part that could not be read)."""
    good, wasted = pick_runs(runs, now)
    good_jobs = read_jobs(good, get)
    wasted_jobs = read_jobs(wasted, get)
    per_machine = {}
    for jobs in good_jobs.values():
        for job in jobs:
            minutes = job_minutes(job)
            if minutes is not None:
                per_machine.setdefault(job.get("name", "?"), []).append(minutes)
    wasted_minutes = sum(m for jobs in wasted_jobs.values() for m in map(job_minutes, jobs) if m is not None)
    return {
        "days": DAYS,
        "runs_read": len(good_jobs),
        "median_minutes": {name: median(v) for name, v in sorted(per_machine.items())},
        "wasted_runs": len(wasted_jobs),
        "wasted_minutes": wasted_minutes,
        "cache": read_cache(get),
    }


def minutes_text(value):
    value = float(value)
    return "%d min" % round(value) if value >= 10 else "%.1f min" % value


def cache_text(cache):
    if cache is None:
        return "could not be read"
    used, count = cache
    gib = used / 1024 ** 3
    return "%.1f GiB of %d GiB used (%d%%), %d caches" % (
        gib, CACHE_LIMIT_BYTES // 1024 ** 3, round(100 * used / CACHE_LIMIT_BYTES), count)


def report_lines(numbers):
    """Markdown lines for the weekly report."""
    out = []
    medians = numbers["median_minutes"]
    if medians:
        out.append("- Middle build time per machine (%d successful runs on main): %s." % (
            numbers["runs_read"], ", ".join("%s %s" % (n, minutes_text(m)) for n, m in medians.items())))
    else:
        out.append("- Middle build time per machine: no successful Build runs on main could be read.")
    out.append("- Build cache: %s." % cache_text(numbers["cache"]))
    out.append("- Wasted minutes (failed, cancelled or timed out Build runs): %d min in %d runs." % (
        round(numbers["wasted_minutes"]), numbers["wasted_runs"]))
    return out
