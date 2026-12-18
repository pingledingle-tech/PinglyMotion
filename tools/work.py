#!/usr/bin/env python3
"""Work board: one small file per job in docs/work/.

    work.py list            table of all jobs (this checkout and open pull requests)
    work.py check           fail when two active jobs claim overlapping files,
                            warn when this branch changes files its job file
                            does not list
    work.py archive         git mv every job file with "Status: done" whose pull
                            request is merged (asked from GitHub) into
                            docs/work/archive/. A job file that still says
                            "Pull request: pending" gets the merged pull request
                            of its branch (asked from GitHub). Skips numbers
                            GitHub does not know. Option: --dry-run (only print
                            what would move)
    work.py check-lists     check the queue in the jobs list (issue 74): warn
                            when the "## Queue" section is missing, or when a
                            queue entry names a pull request that is already
                            merged or closed (its job ran, so it should have
                            left the queue). Always exits 0. Never writes to
                            GitHub. The jobs list holds only the queue and
                            "Waiting for the owner"; what runs is the open pull
                            requests, what is done is their report comments.
                            Options: --annotate (print ::warning:: lines for CI),
                            --body-file PATH (use this text instead of issue 74)

    work.py status          one short read-only answer: every open pull request (draft or
                            ready, branch, merge conflict state, each required check with
                            how long it has run, minutes since the last push, "stopped?"
                            over 40, first line of the latest comment), the last 3 Build
                            runs on main (event=push), the numbered queue lines of the
                            jobs list (issue 74, 100 characters each) and the first line of
                            each test in the owner test list (issue 47). Check runs are
                            read with per_page=100. Never writes to GitHub. Exits 0.

    work.py preflight PATH...  before a job starts: fail when the files it will claim
                            overlap an active job (job files here and on open pull
                            requests), note shared list files it should not claim
    work.py capacity        how many jobs may run now (2 to 5), from the last 24 hours:
                            updates from main per merged job pull request, failed pull
                            request builds and builds busy now. GET only. Exits 0
    work.py gitslot -- CMD  run a git network command (clone, fetch, pull, push) while
                            holding one of two slots: at most two run at once in this
                            session; the others wait
    work.py wishes          the WISHES.md rows that wait in job files ("## Wishes");
                            `archive` folds them into WISHES.md after the merge

Option for list and check:
    --no-remote   do not ask GitHub, use the job files in this checkout only

Option for check:
    --mine        only fail for overlaps that involve the current branch's job

A job file is docs/work/<branch with "/" replaced by "-">.md. Its header is
fixed (see docs/work/README.md):

    Branch: feat/example
    Status: active
    Pull request: #12
    Files:
    - src/example.*
    - docs/EXAMPLE.md

    ## What
    Free text.

Python 3 standard library only. GitHub is reached with the `gh` command
(REST only); if it is missing or fails, the script says so and goes on with
the local files.
"""

import json
import os
import re
import subprocess
import sys
import time
from datetime import datetime, timezone

WORK_DIR = "docs/work"
NOT_JOBS = {"README.md", "HISTORY.md"}
STATUSES = ("active", "done")
JOBS_LIST_ISSUE = 74
ARCHIVE_DIR = WORK_DIR + "/archive"


def run(*cmd):
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def git(*args):
    return run("git", *args)


def job_file_name(branch):
    return branch.replace("/", "-") + ".md"


# ---------------------------------------------------------------- parsing


class Job:
    def __init__(self, branch, status, pull_request, files, source, problems):
        self.what = ""  # first sentence of "## What", set by parse_job
        self.branch = branch
        self.status = status
        self.pull_request = pull_request
        self.files = files
        self.source = source  # "local" or "pull request #N"
        self.problems = problems

    @property
    def active(self):
        return self.status == "active"


def parse_job(text, source="local"):
    """Read the fixed header of a job file. Never raises; collects problems."""
    fields = {}
    files = []
    problems = []
    in_files = False
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("##"):
            break
        if in_files and line.startswith("- "):
            pattern = line[2:].strip().strip("`")
            if pattern:
                files.append(pattern)
            continue
        if not line:
            in_files = False
            continue
        m = re.match(r"^(Branch|Status|Pull request|Files):\s*(.*)$", line)
        if not m:
            in_files = False
            continue
        key, value = m.group(1), m.group(2).strip()
        in_files = key == "Files"
        if key == "Files":
            if value:
                problems.append("'Files:' must be followed by a list, one '- path' per line")
        elif key in fields:
            problems.append("'%s:' appears twice" % key)
        else:
            fields[key] = value
    branch = fields.get("Branch", "")
    status = fields.get("Status", "").lower()
    if not branch:
        problems.append("missing 'Branch:'")
    if status not in STATUSES:
        problems.append("'Status:' must be active or done, not '%s'" % fields.get("Status", ""))
    job = Job(branch, status, fields.get("Pull request", ""), files, source, problems)
    job.what = what_sentence(text)
    job.text = text
    return job


def what_sentence(text):
    """First sentence of the '## What' part of a job file ('' if there is none)."""
    m = re.search(r"^##\s+What\s*$", text, re.M)
    if not m:
        return ""
    body = text[m.end():]
    nxt = re.search(r"^##\s", body, re.M)
    if nxt:
        body = body[:nxt.start()]
    flat = " ".join(body.split())
    end = re.search(r"[.!?](?=\s|$)", flat)
    return flat[:end.end()] if end else flat


def pr_number(value):
    """Number from a 'Pull request:' value such as '#12', or None."""
    m = re.match(r"^#?(\d+)$", (value or "").strip())
    return int(m.group(1)) if m else None


def local_jobs(root="."):
    jobs = []
    directory = os.path.join(root, WORK_DIR)
    if not os.path.isdir(directory):
        return jobs
    for name in sorted(os.listdir(directory)):
        if not name.endswith(".md") or name in NOT_JOBS:
            continue
        with open(os.path.join(directory, name), encoding="utf-8") as handle:
            job = parse_job(handle.read())
        if job.branch and job_file_name(job.branch) != name:
            job.problems.append(
                "file name %s does not match branch %s (expected %s)"
                % (name, job.branch, job_file_name(job.branch))
            )
        job.source = "local " + name
        jobs.append(job)
    return jobs


# ----------------------------------------------------------------- GitHub


def repo_slug():
    slug = os.environ.get("GITHUB_REPOSITORY", "").strip()
    if slug:
        return slug
    url = git("remote", "get-url", "origin").strip()
    m = re.search(r"github\.com[:/]+([^/]+)/([^/]+?)(?:\.git)?/?$", url)
    if not m:
        raise RuntimeError("cannot read owner/repo from the origin URL")
    return m.group(1) + "/" + m.group(2)


def gh_api(*args):
    return run("gh", "api", *args)


def remote_jobs(notes):
    """Job files on the head branches of open pull requests.

    Returns a list of Jobs. Anything that goes wrong is added to `notes`.
    """
    try:
        slug = repo_slug()
        out = gh_api(
            "--paginate",
            "repos/%s/pulls?state=open&per_page=100" % slug,
            "--jq",
            ".[] | {number: .number, ref: .head.ref, repo: .head.repo.full_name}",
        )
    except FileNotFoundError:
        notes.append("gh is not installed: open pull requests not checked, local files only")
        return []
    except (subprocess.CalledProcessError, RuntimeError) as error:
        detail = (getattr(error, "stderr", "") or str(error)).strip()
        last = detail.splitlines()[-1] if detail else "no details"
        notes.append("GitHub call failed (%s): local files only" % last)
        return []
    jobs = []
    for line in out.splitlines():
        if not line.strip():
            continue
        pr = json.loads(line)
        repo = pr.get("repo") or slug
        path = "repos/%s/contents/%s/%s" % (repo, WORK_DIR, job_file_name(pr["ref"]))
        try:
            text = gh_api("-H", "Accept: application/vnd.github.raw", "-X", "GET", path, "-f", "ref=" + pr["ref"])
        except subprocess.CalledProcessError:
            notes.append("pull request #%d (%s) has no job file" % (pr["number"], pr["ref"]))
            continue
        job = parse_job(text, "pull request #%d" % pr["number"])
        if not job.pull_request or job.pull_request.lower() in ("pending", "none", "-"):
            job.pull_request = "#%d" % pr["number"]
        jobs.append(job)
    return jobs


def collect(no_remote, current):
    notes = []
    jobs = {}
    for job in local_jobs():
        jobs[job.branch] = job
    if not no_remote:
        for job in remote_jobs(notes):
            if job.branch != current:  # the checkout is newer than the pushed branch
                jobs[job.branch] = job
    return jobs, notes


# --------------------------------------------------------------- patterns


def glob_regex(pattern):
    """'**' crosses '/', '*' and '?' do not. A trailing '/' means the whole directory."""
    if pattern.endswith("/"):
        pattern += "**"
    out = []
    i = 0
    while i < len(pattern):
        c = pattern[i]
        if pattern.startswith("**/", i):
            out.append("(?:.*/)?")
            i += 3
        elif pattern.startswith("**", i):
            out.append(".*")
            i += 2
        elif c == "*":
            out.append("[^/]*")
            i += 1
        elif c == "?":
            out.append("[^/]")
            i += 1
        else:
            out.append(re.escape(c))
            i += 1
    return re.compile("^" + "".join(out) + "$")


def has_glob(pattern):
    return pattern.endswith("/") or any(c in pattern for c in "*?")


def matches(pattern, path):
    return glob_regex(pattern).match(path) is not None


def overlap(a, b, repo_files):
    """Path (or pattern) that both patterns claim, or None."""
    if a == b:
        return a
    ra, rb = glob_regex(a), glob_regex(b)
    for path in repo_files:
        if ra.match(path) and rb.match(path):
            return path
    # files that do not exist yet: a literal path against a pattern
    if not has_glob(a) and rb.match(a):
        return a
    if not has_glob(b) and ra.match(b):
        return b
    return None


def job_overlaps(job_a, job_b, repo_files):
    found = []
    for a in job_a.files:
        for b in job_b.files:
            where = overlap(a, b, repo_files)
            if where:
                found.append((a, b, where))
    return found


def all_overlaps(jobs, repo_files, mine=None):
    active = sorted((j for j in jobs if j.active), key=lambda j: j.branch)
    result = []
    for i, a in enumerate(active):
        for b in active[i + 1:]:
            if mine and mine not in (a.branch, b.branch):
                continue
            found = job_overlaps(a, b, repo_files)
            if found:
                result.append((a, b, found))
    return result


def unlisted_changes(job, changed):
    """Changed paths the job file does not list. The job's own file and job files
    moved into docs/work/archive/ by `archive` never need listing, nor WISHES.md, into which
    `archive` folds the wish rows of the moved files."""
    own = WORK_DIR + "/" + job_file_name(job.branch) if job.branch else None
    return [p for p in changed if p != own and not p.startswith(ARCHIVE_DIR + "/") and p != WISHES_FILE
            and not any(matches(pat, p) for pat in job.files)]


# --------------------------------------------------------------- commands


def current_branch():
    name = os.environ.get("GITHUB_HEAD_REF", "").strip()
    if name:
        return name
    try:
        name = git("rev-parse", "--abbrev-ref", "HEAD").strip()
    except subprocess.CalledProcessError:
        return ""
    return "" if name == "HEAD" else name


def cmd_list(no_remote):
    jobs, notes = collect(no_remote, current_branch())
    rows = [("Branch", "Status", "Files", "Pull request")]
    for job in sorted(jobs.values(), key=lambda j: (j.status != "active", j.branch)):
        rows.append((job.branch, job.status or "?", ", ".join(job.files) or "-", job.pull_request or "-"))
    widths = [max(len(r[i]) for r in rows) for i in range(3)]
    for r in rows:
        print("  ".join(r[i].ljust(widths[i]) for i in range(3)) + "  " + r[3])
    for note in notes:
        print("note: " + note, file=sys.stderr)
    for job in jobs.values():
        for problem in job.problems:
            print("problem in %s: %s" % (job.source, problem), file=sys.stderr)
    return 0


def changed_files():
    try:
        out = git("diff", "--name-only", "origin/main...HEAD")
    except subprocess.CalledProcessError:
        return None
    return [line for line in out.splitlines() if line]


def cmd_check(no_remote, mine_only):
    branch = current_branch()
    jobs, notes = collect(no_remote, branch)
    status = 0
    for note in notes:
        print("note: " + note, file=sys.stderr)

    for job in jobs.values():
        for problem in job.problems:
            print("job file problem (%s): %s" % (job.source, problem))
            if job.source.startswith("local"):
                status = 1

    repo_files = [p for p in git("ls-files").splitlines() if p]
    mine = branch if mine_only and branch in jobs else None
    for a, b, found in all_overlaps(list(jobs.values()), repo_files, mine):
        status = 1
        print("OVERLAP between active jobs %s (%s) and %s (%s):" % (a.branch, a.source, b.branch, b.source))
        for pa, pb, where in found[:10]:
            print("  %s  <->  %s   (both claim %s)" % (pa, pb, where))
        if len(found) > 10:
            print("  ... and %d more" % (len(found) - 10))

    if branch and branch not in ("main", "master"):
        changed = changed_files()
        own = jobs.get(branch)
        if changed is None:
            print("warning: cannot compare with origin/main, changed files not checked")
        elif own is None:
            if changed:
                print("warning: no job file %s/%s for branch %s" % (WORK_DIR, job_file_name(branch), branch))
        else:
            for path in unlisted_changes(own, changed):
                print("warning: %s changes %s, which its job file does not list" % (branch, path))
    if status == 0:
        print("No overlapping jobs.")
    return status


# ---------------------------------------------------------------- archive


def archive_plan(jobs, states):
    """(moves, skipped): what `archive` moves and what it leaves, with a reason.

    jobs    Job objects read from local files (source is "local <file name>")
    states  {pull request number: "open" | "merged" | "closed"}; unknown numbers are absent
    moves   [file name] of done jobs whose pull request is merged
    skipped [(file name, reason)] for done jobs that stay
    """
    moves, skipped = [], []
    for job in sorted(jobs, key=lambda j: j.source):
        name = job.source.split(" ", 1)[-1]
        if job.status != "done":
            continue
        n = pr_number(job.pull_request)
        if n is None:
            skipped.append((name, "no pull request number (%s)" % (job.pull_request or "empty")))
        elif states.get(n) == "merged":
            moves.append(name)
        elif n in states:
            skipped.append((name, "pull request %d is %s" % (n, states[n])))
        else:
            skipped.append((name, "pull request %d not found on GitHub" % n))
    return moves, skipped


def archive_name(name, archive_dir, jobs):
    """The file name to use in the archive: the same name, or with the pull request number added when
    a job from an earlier round already used that name (branch names such as claude/project-thread-x
    come back)."""
    if not os.path.exists(os.path.join(archive_dir, name)):
        return name
    stem, ext = os.path.splitext(name)
    number = None
    for job in jobs:
        if job.source.split(" ", 1)[-1] == name:
            number = pr_number(job.pull_request)
    return "%s-pr%s%s" % (stem, number if number is not None else "x", ext)


def pull_for_branch(pulls):
    """The pull request number a done job file with "Pull request: pending" belongs to, from the
    pull requests whose head is its branch: the newest merged one (the job file reached main through
    it), else the newest one, else None. Branch names such as claude/project-thread-x come back,
    so a newer open pull request of the same name must not hide the merged one."""
    merged = [p for p in pulls if p.get("merged_at")]
    pick = merged or list(pulls)
    return max(p.get("number", 0) for p in pick) if pick else None


def cmd_archive(dry_run):
    jobs = local_jobs()
    done = [j for j in jobs if j.status == "done"]
    try:
        slug = repo_slug()
    except (RuntimeError, subprocess.CalledProcessError, FileNotFoundError) as error:
        print("cannot read owner/repo (%s): nothing moved" % error)
        return 1
    for job in done:
        if pr_number(job.pull_request) is not None or not job.branch:
            continue
        try:
            pulls = json.loads(gh_api("repos/%s/pulls?state=all&per_page=100&head=%s:%s"
                                      % (slug, slug.split("/")[0], job.branch)))
        except (FileNotFoundError, subprocess.CalledProcessError, ValueError):
            continue  # reported below as "no pull request number"
        n = pull_for_branch(pulls)
        if n is not None:
            print("%s says %s; its branch's pull request is %d" % (job.source.split(" ", 1)[-1], job.pull_request or "nothing", n))
            job.pull_request = "#%d" % n
    numbers = sorted({pr_number(j.pull_request) for j in done if pr_number(j.pull_request) is not None})
    states = {}
    for n in numbers:
        try:
            info = json.loads(gh_api("repos/%s/pulls/%d" % (slug, n), "--jq",
                                     "{state, merged: (.merged_at != null)}"))
        except FileNotFoundError:
            print("gh is not installed: nothing moved")
            return 1
        except subprocess.CalledProcessError as error:
            text = (error.stderr or "").lower()
            if "404" in text or "not found" in text:
                continue  # not a pull request: reported as not found
            print("GitHub call for pull request %d failed: nothing moved" % n)
            return 1
        states[n] = "merged" if info.get("merged") else info.get("state", "closed")
    moves, skipped = archive_plan(jobs, states)
    for name, reason in skipped:
        print("skipped %s: %s" % (name, reason))
    moved = []
    if moves:
        os.makedirs(ARCHIVE_DIR, exist_ok=True)
    for name in moves:
        if dry_run:
            print("would move %s/%s to %s/" % (WORK_DIR, name, ARCHIVE_DIR))
        else:
            target = archive_name(name, ARCHIVE_DIR, jobs)
            git("mv", "%s/%s" % (WORK_DIR, name), "%s/%s" % (ARCHIVE_DIR, target))
            moved.append(target)
            print("moved %s/%s to %s/%s" % (WORK_DIR, name, ARCHIVE_DIR, target))
    if not moves:
        print("Nothing to archive.")
    elif not dry_run:
        fold_wishes([os.path.join(ARCHIVE_DIR, n) for n in moved])
    return 0


# ------------------------------------------------------ jobs list (issue 74)

_PR_LIST = re.compile(r"pull requests?\s+#?(\d+(?:(?:,\s*and\s+|,\s*|\s+and\s+)#?\d+)*)", re.I)
_BARE = re.compile(r"(?<![\w&/])#(\d+)\b")


def pull_refs(text):
    """Numbers named as 'pull request N', 'pull requests N, M and K' or '#N', in order."""
    found = []
    for m in _PR_LIST.finditer(text):
        for n in re.findall(r"\d+", m.group(1)):
            found.append((m.start(1), int(n)))
    for m in _BARE.finditer(text):
        found.append((m.start(), int(m.group(1))))
    seen = []
    for _, n in sorted(found, key=lambda x: x[0]):
        if n not in seen:
            seen.append(n)
    return seen


def list_section(body, title_start):
    """Text of the '## <title_start>...' part of the jobs list, '' if missing.
    The title must start with title_start as a whole word ('Queue' does not
    match '## Queued')."""
    lines = body.splitlines()
    out = []
    inside = False
    for line in lines:
        if line.startswith("## "):
            if inside:
                break
            inside = re.match(re.escape(title_start.lower()) + r"\b", line[3:].strip().lower()) is not None
            continue
        if inside:
            out.append(line)
    return "\n".join(out)


def check_lists(body, states):
    """Findings (list of strings) for the queue in the jobs list text.

    states   {pull request number: "open" | "merged" | "closed"}; numbers that
             are not pull requests (issues) are simply absent
    """
    if not any(line.startswith("## ") and re.match(r"queue\b", line[3:].strip().lower())
               for line in body.splitlines()):
        return ["#%d has no '## Queue' section" % JOBS_LIST_ISSUE]
    findings = []
    for n in pull_refs(list_section(body, "Queue")):
        if states.get(n) in ("merged", "closed"):
            findings.append("pull request %d is %s but still named in the queue in #%d"
                            % (n, states[n], JOBS_LIST_ISSUE))
    return findings


def gh_lines(path, jq):
    out = gh_api("--paginate", path, "--jq", jq)
    return [json.loads(x) for x in out.splitlines() if x.strip()]


def fetch_states(slug, numbers, notes):
    """{number: "open" | "merged" | "closed"} for the pull requests among
    `numbers` (issue numbers are left out), or None when GitHub cannot be asked."""
    states = {}
    for n in numbers:
        try:
            info = json.loads(gh_api("repos/%s/pulls/%d" % (slug, n), "--jq", "{state, merged: (.merged_at != null)}"))
        except FileNotFoundError:
            notes.append("gh is not installed: GitHub not checked")
            return None
        except subprocess.CalledProcessError as error:
            text = (error.stderr or "").lower()
            if "404" in text or "not found" in text:
                continue  # not a pull request (an issue number)
            last = (error.stderr or "").strip().splitlines()
            notes.append("GitHub call failed (%s)" % (last[-1] if last else "no details"))
            return None
        states[n] = "merged" if info.get("merged") else info.get("state", "closed")
    return states


def fetch_body(slug, notes):
    try:
        return gh_api("repos/%s/issues/%d" % (slug, JOBS_LIST_ISSUE), "--jq", ".body")
    except FileNotFoundError:
        notes.append("gh is not installed: cannot read issue %d" % JOBS_LIST_ISSUE)
    except subprocess.CalledProcessError as error:
        last = (error.stderr or "").strip().splitlines()
        notes.append("cannot read issue %d (%s)" % (JOBS_LIST_ISSUE, last[-1] if last else "no details"))
    return None


def cmd_check_lists(annotate, body_file):
    notes = []
    body = None
    slug = None
    try:
        slug = repo_slug()
    except (RuntimeError, subprocess.CalledProcessError, FileNotFoundError):
        notes.append("cannot read owner/repo")
    if body_file:
        with open(body_file, encoding="utf-8") as handle:
            body = handle.read()
    elif slug:
        body = fetch_body(slug, notes)
    states = None
    if body is not None and slug:
        states = fetch_states(slug, pull_refs(list_section(body, "Queue")), notes)
    findings = []
    if states is None:
        for note in notes:
            findings.append("could not finish the check: " + note)
    else:
        findings = check_lists(body, states)
        if not findings:
            print("The queue in the jobs list (#%d) names no merged or closed pull request." % JOBS_LIST_ISSUE)
    for f in findings:
        print(("::warning::" + f) if annotate else "warning: " + f)
    return 0


STALE_MINUTES = 40


def latest_runs(runs):
    """{check name: run} keeping only the newest run (by started_at) of each name."""
    best = {}
    for run_ in runs:
        name = run_.get("name") or "?"
        if name not in best or (run_.get("started_at") or "") > (best[name].get("started_at") or ""):
            best[name] = run_
    return best


def run_state(run_):
    """One word for a check run: passed, failed, running, cancelled, skipped, ..."""
    if run_.get("status") != "completed":
        return "running"
    conclusion = run_.get("conclusion") or "unknown"
    return {"success": "passed", "neutral": "passed", "failure": "failed", "timed_out": "failed",
            "action_required": "failed", "startup_failure": "failed"}.get(conclusion, conclusion)


def minutes_since(iso, now):
    """Whole minutes from an ISO time like 2026-11-22T21:00:00Z to `now` (a datetime); None if unreadable."""
    try:
        then = datetime.strptime(iso, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
    except (TypeError, ValueError):
        return None
    return max(0, int((now - then).total_seconds() // 60))


def merge_text(state):
    if not state or state == "unknown":
        return "unknown"
    return {"dirty": "CONFLICT", "clean": "no conflict", "behind": "behind main (no conflict)",
            "blocked": "no conflict (blocked by rules/checks)", "unstable": "no conflict (a check is not green)",
            "has_hooks": "no conflict", "draft": "no conflict (draft)"}.get(state, state)


REQUIRED_CHECKS = ("linux", "windows", "asan-ubsan", "privacy", "analyze", "dependency-review")
TESTS_ISSUE = 47
LINE_CHARS = 100


def clip(text, size=LINE_CHARS):
    text = " ".join((text or "").split())
    return text if len(text) <= size else text[:size - 1] + "\u2026"


def check_text(name, run_, now):
    """'linux passed 10 min', 'windows running 7 min', 'asan-ubsan not started'."""
    if not run_:
        return "%s not started" % name
    state = run_state(run_)
    start = run_.get("started_at")
    end = run_.get("completed_at") if state != "running" else None
    if state == "running":
        minutes = minutes_since(start, now)
    elif start and end:
        minutes = minutes_since(start, datetime.strptime(end, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc))
    else:
        minutes = None
    return "%s %s%s" % (name, state, "" if minutes is None else " %d min" % minutes)


def first_line(text):
    for line in (text or "").splitlines():
        if line.strip():
            return clip(line.strip("# *_`>-").strip() or line.strip())
    return ""


def format_pull(pull, runs, minutes, comment=None, now=None):
    """Lines for one pull request from canned or live data. `pull` has number, title, draft, head.ref,
    mergeable_state; `runs` is the list of check runs of its head commit; `comment` the latest comment text."""
    now = now or datetime.now(timezone.utc)
    last = "unknown" if minutes is None else "%d min ago%s" % (minutes, " (stopped?)" if minutes > STALE_MINUTES else "")
    branch = (pull.get("head") or {}).get("ref", "?")
    lines = ["#%d %s | %s | %s | push %s | merge: %s" % (
        pull["number"], clip(pull.get("title", ""), 60), "draft" if pull.get("draft") else "ready", branch, last,
        merge_text(pull.get("mergeable_state")))]
    latest = latest_runs(runs)
    if not latest:
        lines.append("  checks: none yet")
    else:
        lines.append("  " + "; ".join(check_text(n, latest.get(n), now) for n in REQUIRED_CHECKS))
    if comment is not None:
        lines.append("  latest comment: %s" % (first_line(comment) or "(empty)"))
    return lines


def format_builds(runs):
    """One line per Build run on main (event=push): number, result, start."""
    if not runs:
        return ["  none found"]
    out = []
    for r in runs[:3]:
        out.append("  Build #%s %s, %s" % (r.get("run_number", "?"), run_state(r), (r.get("created_at") or "?").replace("T", " ").rstrip("Z") + " UTC"))
    return out


def queue_lines(body):
    """The numbered lines of the '## Queue' section of the jobs list, each cut to 100 characters."""
    section = list_section(body or "", "Queue")
    return [clip(l) for l in section.splitlines() if re.match(r"\s*\d+\.\s", l)]


def test_lines(body):
    """First line of each test in the owner test list (paragraphs after the intro paragraph)."""
    paragraphs = [p for p in re.split(r"\n\s*\n", (body or "").strip()) if p.strip()]
    out = [first_line(p) for p in paragraphs[1:]]
    return [l for l in out if l and not l.startswith("Generated by") and l.strip("-") != ""]


def read_mergeable(slug, number, tries=5, pause=3):
    """The pull request with mergeable_state; asks again a few times while GitHub
    has not computed it (null or "unknown"). Leaves it "unknown" if it never does."""
    pull = None
    for attempt in range(tries):
        pull = json.loads(gh_api("repos/%s/pulls/%d" % (slug, number)))
        if pull.get("mergeable_state") not in (None, "unknown"):
            return pull
        if attempt + 1 < tries:
            time.sleep(pause)
    pull["mergeable_state"] = "unknown"
    return pull


def say_error(what, error):
    last = ((getattr(error, "stderr", "") or str(error)).strip().splitlines() or ["no details"])[-1]
    print("%s: could not read (%s)" % (what, last))


def cmd_status():
    """One short, read-only answer: open pull requests, last Build runs on main, the queue, the owner tests."""
    try:
        slug = repo_slug()
        numbers = [p["number"] for p in gh_lines("repos/%s/pulls?state=open&per_page=100" % slug, ".[]|{number}")]
    except FileNotFoundError:
        print("gh is not installed: cannot read GitHub")
        return 0
    except (RuntimeError, subprocess.CalledProcessError) as error:
        say_error("open pull requests", error)
        return 0
    now = datetime.now(timezone.utc)
    print("Read from GitHub at %s UTC" % now.strftime("%Y-%m-%d %H:%M"))
    print("")
    print("Open pull requests:" if numbers else "No open pull requests.")
    for number in sorted(numbers):
        try:
            pull = read_mergeable(slug, number)
            sha = pull["head"]["sha"]
            runs = gh_lines("repos/%s/commits/%s/check-runs?per_page=100" % (slug, sha),
                            ".check_runs[]|{name,status,conclusion,started_at,completed_at}")
            date = gh_api("repos/%s/commits/%s" % (slug, sha), "--jq", ".commit.committer.date").strip()
            minutes = minutes_since(date, now)
            comments = json.loads(gh_api("repos/%s/issues/%d/comments?per_page=100" % (slug, number)))
            comment = comments[-1].get("body", "") if comments else None
        except (subprocess.CalledProcessError, KeyError, ValueError) as error:
            say_error("#%d" % number, error)
            continue
        print("\n".join(format_pull(pull, runs, minutes, comment, now)))
    print("")
    print("Last 3 Build runs on main (push):")
    try:
        data = json.loads(gh_api("repos/%s/actions/workflows/build.yml/runs?branch=main&event=push&per_page=3" % slug))
        print("\n".join(format_builds(data.get("workflow_runs", []))))
    except (subprocess.CalledProcessError, ValueError) as error:
        say_error("Build runs", error)
    pkgs = load_packages()
    print("")
    print("Work packages (%s/):" % PACKAGES_DIR)
    if not pkgs:
        print("  none found")
    else:
        for p in pkgs:
            total = p["done"] + p["todo"]
            print("  %s: %s | status=%s | approved=%s | %d/%d" % (
                p.get("id", "?"), p.get("title", p["file"]),
                p.get("status", "?"), p.get("owner-approved", "no"), p["done"], total))
    print("")
    print("Beta tests (%s):" % BETA_TEST_FILE)
    if not os.path.isfile(BETA_TEST_FILE):
        print("  none")
    else:
        with open(BETA_TEST_FILE, encoding="utf-8") as handle:
            open_items = [clip(l.strip()) for l in handle if re.match(r"^\s*-\s+\[ \]", l)]
        print("\n".join("  " + l for l in open_items) if open_items else "  none")
    return 0


PACKAGES_DIR = "docs/packages"
BETA_TEST_FILE = "docs/testing/next-beta.md"
STATUS_FILE = "docs/STATUS.md"


def parse_package(path):
    """Parse header fields and task counts from a docs/packages/WP-*.md file."""
    with open(path, encoding="utf-8") as handle:
        text = handle.read()
    meta = {"file": os.path.basename(path)}
    done = 0
    todo = 0
    in_header = True
    for line in text.splitlines():
        if in_header:
            if not line.strip():
                in_header = False
                continue
            m = re.match(r"^(ID|Title|Status|Owner-approved|Priority|Reason):\s*(.*)$", line)
            if m:
                meta[m.group(1).lower()] = m.group(2).strip()
                continue
        if re.match(r"^\s*-\s+\[x\]", line, re.IGNORECASE):
            done += 1
        elif re.match(r"^\s*-\s+\[ \]", line):
            todo += 1
    meta["done"] = done
    meta["todo"] = todo
    return meta


def load_packages(packages_dir=PACKAGES_DIR):
    if not os.path.isdir(packages_dir):
        return []
    files = sorted(f for f in os.listdir(packages_dir) if f.startswith("WP-") and f.endswith(".md"))
    pkgs = [parse_package(os.path.join(packages_dir, f)) for f in files]
    pkgs.sort(key=lambda p: (int(p.get("priority", "999") or "999"), p.get("id", "")))
    return pkgs


def count_open_tests(path=BETA_TEST_FILE):
    if not os.path.isfile(path):
        return 0
    with open(path, encoding="utf-8") as handle:
        return sum(1 for line in handle if re.match(r"^\s*-\s+\[ \]", line))


# the folder of the package files, seen from docs/STATUS.md
STATUS_LINK_FOLDER = "packages"


def package_links(text):
    """A package's Reason line, with its relative links made to work from docs/STATUS.md.

    The line is written in the packages folder, so a link to a neighbouring package file there must
    get the folder in front when the line is copied into the status page one folder up; otherwise it
    points at a file that does not exist. Web addresses and links to a heading stay as they are."""
    def fix(m):
        target = m.group(1)
        if re.match(r"[a-z][a-z0-9+.-]*:|#|/", target):
            return m.group(0)
        parts = []
        for part in [STATUS_LINK_FOLDER] + target.split("/"):
            if part == ".." and parts:
                parts.pop()
            elif part not in ("", "."):
                parts.append(part)
        return "](%s)" % "/".join(parts)
    return re.sub(r"\]\(([^)\s]+)\)", fix, text)


def render_status(packages, open_pulls=None, open_tests=0):
    lines = [
        "# Project Status (Generated)",
        "",
        "Generated by `python3 tools/work.py render-status --write`. Do not edit by hand.",
        "",
        "## Open Pull Requests",
        "",
    ]
    if open_pulls:
        for pr in open_pulls:
            kind = "draft" if pr.get("draft") else "ready"
            lines.append("- **#%s** (%s) — %s (`%s`)" % (
                pr.get("number", "?"), kind, pr.get("title", ""), (pr.get("head") or {}).get("ref", "?")))
    elif open_pulls is None:
        lines.append("- *Not listed in this file, because the list would be out of date at once. The live list is `gh pr list`; running work is the open pull requests.*")
    else:
        lines.append("- None running right now.")
    lines += [
        "",
        "## Work Packages (`docs/packages/`)",
        "",
        # one paragraph per package with an empty line between them (not a table): two jobs that
        # change the lines of different packages then never touch neighbouring lines, so GitHub
        # does not call it a conflict
        "Each line: ID, package, status, owner approval, ticked items, reason.",
        "",
    ]
    for p in packages:
        total = p["done"] + p["todo"]
        progress = "%d / %d" % (p["done"], total)
        lines.append("- **%s** [%s](packages/%s) · %s · approved: %s · %s · %s" % (
            p.get("id", "?"), p.get("title", p["file"]), p["file"],
            p.get("status", "?"), p.get("owner-approved", "no"),
            progress, package_links(p.get("reason", ""))))
        lines.append("")
    lines += [
        "## Other Lists",
        "",
        # no count of open items here: every job that adds a test step would change this one line
        "- **Beta test checklist:** [`docs/testing/next-beta.md`](testing/next-beta.md)",
        "- **Parked items:** [`docs/packages/PARKED.md`](packages/PARKED.md)",
        "",
    ]
    return "\n".join(lines)


def cmd_render_status(write, no_remote):
    packages = load_packages()
    open_tests = count_open_tests()
    open_pulls = None
    # The file in the repository never lists open pull requests: the list would be out of date as
    # soon as the next pull request merges. `gh pr list` is the live list.
    if not no_remote and not write:
        try:
            slug = repo_slug()
            open_pulls = gh_lines("repos/%s/pulls?state=open&per_page=100" % slug,
                                  ".[]|{number,title,draft,head:{ref:.head.ref}}")
        except (FileNotFoundError, RuntimeError, subprocess.CalledProcessError):
            open_pulls = None
    md = render_status(packages, open_pulls=open_pulls, open_tests=open_tests)
    if write:
        with open(STATUS_FILE, "w", encoding="utf-8") as handle:
            handle.write(md)
        print("Wrote %s" % STATUS_FILE)
    else:
        print(md)
    return 0


# ------------------------------------------------- parallel jobs (up to five)
#
# Up to five jobs may run at once when their files do not overlap; at most two git network
# operations (clone, fetch, pull, push) run at once in one session; the limit drops by itself
# when the last day showed many merge conflicts, failed builds or a full CI queue
# (CLAUDE.md, "Parallel jobs"). Measured on 4-8 Dec 2026: 51 of the 75 updates from main after
# 5 Dec were conflicts in docs/packages/WISHES.md alone, so jobs write their wish rows into
# their own job file and `archive` folds them into WISHES.md after the merge.

WISHES_FILE = "docs/packages/WISHES.md"
LIST_FILES = ("docs/STATUS.md", WISHES_FILE, "docs/packages/PARKED.md", "docs/testing/next-beta.md")
MAX_JOBS = 5
MIN_JOBS = 2
GIT_SLOTS = 2


def section_text(text, title):
    """The body of the '## <title>' section of a job file ('' if there is none)."""
    m = re.search(r"^##\s+%s\s*$" % re.escape(title), text or "", re.M)
    if not m:
        return ""
    body = text[m.end():]
    nxt = re.search(r"^##\s", body, re.M)
    return body[:nxt.start()] if nxt else body


def wish_key(line):
    """A WISHES.md row starts with its date and is known by its first three cells (date, source,
    wish), as in merge_lines.py. The header and the |---| line are no rows."""
    cells = [c.strip() for c in line.strip().strip("|").split("|")]
    if not line.lstrip().startswith("|") or len(cells) < 3 or not re.match(r"^\d{4}-\d{2}-\d{2}$", cells[0]):
        return None
    return tuple(cells[:3])


def wish_rows(text):
    """The WISHES.md rows a job file carries in its '## Wishes' section, in order."""
    return [line.strip() for line in section_text(text, "Wishes").splitlines() if wish_key(line)]


def fold_rows(wishes, rows):
    """WISHES.md text with the rows put in: a row whose key is already there replaces that row,
    the others go to the top of the table (newest first) in the order given. Returns (text, changed, added)."""
    lines = wishes.split("\n")
    where = {}
    head = None
    for i, line in enumerate(lines):
        if head is None and re.match(r"^\|\s*-{3,}", line.strip()):
            head = i
        elif head is not None and wish_key(line):
            where.setdefault(wish_key(line), i)
    if head is None:
        raise ValueError("no table in %s" % WISHES_FILE)
    new, changed = [], 0
    for row in rows:
        if not wish_key(row):
            continue
        i = where.get(wish_key(row))
        if i is None:
            if row not in new:
                new.append(row)
        elif lines[i] != row:
            lines[i] = row
            changed += 1
    lines[head + 1:head + 1] = new
    return "\n".join(lines), changed, len(new)


def fold_wishes(paths):
    """Put the '## Wishes' rows of the given (archived) job files into WISHES.md and stage it."""
    rows = []
    for path in paths:
        with open(path, encoding="utf-8") as handle:
            rows += wish_rows(handle.read())
    if not rows:
        return
    with open(WISHES_FILE, encoding="utf-8") as handle:
        text = handle.read()
    text, changed, added = fold_rows(text, rows)
    with open(WISHES_FILE, "w", encoding="utf-8") as handle:
        handle.write(text)
    git("add", WISHES_FILE)
    print("%s: %d row(s) changed, %d added from merged job files" % (WISHES_FILE, changed, added))


def cmd_wishes(no_remote):
    """The wish rows that wait in job files (open pull requests or not yet archived)."""
    jobs, notes = collect(no_remote, current_branch())
    for note in notes:
        print("note: " + note, file=sys.stderr)
    found = 0
    for job in sorted(jobs.values(), key=lambda j: j.branch):
        for row in wish_rows(getattr(job, "text", "")):
            found += 1
            print("%s (%s, %s): %s" % (job.branch, job.status, job.pull_request or "no pull request", row))
    if not found:
        print("No wish rows wait in job files.")
    return 0


def holds_files(job):
    """A job holds its files while it is active or while its pull request is open (a job marks
    itself done before its pull request merges)."""
    return job.active or job.source.startswith("pull request")


def preflight_problems(planned, jobs, repo_files):
    """(overlaps, list_files) for a planned job: [(job, found)] with jobs that hold files it
    shares, and the shared list files it names (those changes belong in the job file instead)."""
    overlaps = []
    for job in sorted(jobs, key=lambda j: j.branch):
        if holds_files(job):
            # the shared list files are merged line by line or folded after the merge: not a conflict
            found = [f for f in job_overlaps(planned, job, repo_files) if f[2] not in LIST_FILES]
            if found:
                overlaps.append((job, found))
    lists = [f for f in LIST_FILES if any(matches(p, f) or p == f for p in planned.files)]
    return overlaps, lists


def cmd_preflight(patterns, no_remote):
    if not patterns:
        print("usage: work.py preflight PATH_OR_PATTERN... (the Files: the new job will claim)")
        return 2
    planned = parse_job("Branch: (planned)\nStatus: active\nFiles:\n%s\n"
                        % "\n".join("- " + p for p in patterns))
    jobs, notes = collect(no_remote, None)
    for note in notes:
        print("note: " + note, file=sys.stderr)
    repo_files = [p for p in git("ls-files").splitlines() if p]
    overlaps, lists = preflight_problems(planned, list(jobs.values()), repo_files)
    for job, found in overlaps:
        print("CONFLICT with %s (%s):" % (job.branch, job.source))
        for a, b, where in found[:10]:
            print("  %s  <->  %s   (both claim %s)" % (a, b, where))
    for path in lists:
        print("note: %s is a shared list file: write wish rows in the job file's '## Wishes' "
              "section, tick packages, but do not claim the list files" % path)
    running = sum(1 for j in jobs.values() if holds_files(j))
    print("running jobs: %d (limit up to %d; run `work.py capacity` for today's limit)" % (running, MAX_JOBS))
    if overlaps:
        print("Do not start: wait for the job above, or start a job with other files.")
        return 1
    print("No file conflict: the job may start when a slot is free.")
    return 0


def job_limit(merged, syncs, failed_builds, finished_builds, busy_builds):
    """(limit, reasons): how many jobs may run now, from the last day's numbers.

    merged          job pull requests merged in the window
    syncs           updates from main (merge commits) in those pull requests
    failed_builds   Build runs of pull requests that failed in the window
    finished_builds Build runs of pull requests that finished (success or failure)
    busy_builds     Build runs queued or running right now
    """
    limit, reasons = MAX_JOBS, []
    if merged < 4:
        limit = 4
        reasons.append("only %d merged job(s) in the window: start at 4" % merged)
    sync_rate = syncs / merged if merged else 0.0
    fail_rate = failed_builds / finished_builds if finished_builds else 0.0
    if sync_rate > 1.0 or fail_rate > 0.25:
        limit = MIN_JOBS
    elif sync_rate > 0.5 or fail_rate > 0.15:
        limit = min(limit, 3)
    if merged:
        reasons.append("%.2f updates from main per merged pull request (over 0.5 gives 3, over 1.0 gives 2)" % sync_rate)
    if finished_builds:
        reasons.append("%.0f%% of pull request builds failed (over 15%% gives 3, over 25%% gives 2)" % (100 * fail_rate))
    if busy_builds >= 2 * MIN_JOBS:
        limit = MIN_JOBS
        reasons.append("%d builds queued or running: CI is full, start nothing new beyond %d" % (busy_builds, MIN_JOBS))
    return max(MIN_JOBS, limit), reasons


def cmd_capacity(hours=24):
    """Read the last day from GitHub (GET only) and print today's job limit."""
    try:
        slug = repo_slug()
        since = datetime.now(timezone.utc).timestamp() - hours * 3600
        pulls = json.loads(gh_api("repos/%s/pulls?state=closed&per_page=100&sort=updated&direction=desc" % slug))
        open_pulls = json.loads(gh_api("repos/%s/pulls?state=open&per_page=100" % slug))
        merged = [p for p in pulls if p.get("merged_at") and p["head"]["ref"].startswith("claude/")
                  and datetime.fromisoformat(p["merged_at"].replace("Z", "+00:00")).timestamp() >= since]
        syncs = 0
        for p in merged:
            commits = json.loads(gh_api("repos/%s/pulls/%d/commits?per_page=100" % (slug, p["number"])))
            syncs += sum(1 for c in commits if len(c.get("parents", [])) > 1)
        day = datetime.fromtimestamp(since, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        runs = json.loads(gh_api("repos/%s/actions/workflows/build.yml/runs?event=pull_request&per_page=100&created=%%3E%%3D%s"
                                 % (slug, day)))["workflow_runs"]
    except FileNotFoundError:
        print("gh is not installed: limit unknown, use %d" % MIN_JOBS)
        return 1
    except (subprocess.CalledProcessError, RuntimeError, ValueError, KeyError) as error:
        print("GitHub call failed (%s): limit unknown, use %d" % (str(error).splitlines()[0], MIN_JOBS))
        return 1
    finished = [r for r in runs if r.get("conclusion") in ("success", "failure")]
    failed = sum(1 for r in finished if r["conclusion"] == "failure")
    busy = sum(1 for r in runs if r.get("status") in ("queued", "in_progress", "waiting", "pending"))
    limit, reasons = job_limit(len(merged), syncs, failed, len(finished), busy)
    running = sum(1 for p in open_pulls if p["head"]["ref"].startswith("claude/") and not p.get("draft"))
    drafts = sum(1 for p in open_pulls if p["head"]["ref"].startswith("claude/") and p.get("draft"))
    print("Last %d h: %d job pull requests merged, %d updates from main, %d of %d pull request builds failed, %d builds busy now."
          % (hours, len(merged), syncs, failed, len(finished), busy))
    for reason in reasons:
        print("- " + reason)
    print("Job limit now: %d. Open job pull requests: %d ready, %d draft." % (limit, running, drafts))
    return 0


def git_slot_paths(directory=None):
    directory = directory or os.path.join(os.environ.get("TMPDIR", "/tmp"), "pinglymotion-git-slots")
    os.makedirs(directory, exist_ok=True)
    return [os.path.join(directory, "slot%d.lock" % i) for i in range(GIT_SLOTS)]


def acquire_git_slot(directory=None, wait=3600.0, pause=1.0):
    """An open, locked slot file (one of GIT_SLOTS), or None after `wait` seconds."""
    import fcntl
    deadline = time.monotonic() + wait
    told = False
    while True:
        for path in git_slot_paths(directory):
            handle = open(path, "a")
            try:
                fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
                return handle
            except OSError:
                handle.close()
        if time.monotonic() >= deadline:
            return None
        if not told:
            print("waiting for a free git slot (%d git network operations already run)" % GIT_SLOTS, file=sys.stderr)
            told = True
        time.sleep(pause)


def cmd_gitslot(command):
    """Run one git network command (clone, fetch, pull, push) while holding one of two slots."""
    if not command:
        print("usage: work.py gitslot -- git push -u origin BRANCH")
        return 2
    slot = acquire_git_slot()
    if slot is None:
        print("no git slot became free within an hour", file=sys.stderr)
        return 1
    try:
        return subprocess.call(command)
    finally:
        slot.close()


def main(argv):
    args = [a for a in argv[1:]]
    if args[:1] == ["gitslot"]:
        rest = args[1:]
        return cmd_gitslot(rest[1:] if rest[:1] == ["--"] else rest)
    if args[:1] == ["preflight"]:
        return cmd_preflight([a for a in args[1:] if not a.startswith("--")], "--no-remote" in args)
    no_remote = "--no-remote" in args
    mine = "--mine" in args
    annotate = "--annotate" in args
    write = "--write" in args
    values = {}
    for opt in ("--body-file",):
        if opt in args:
            i = args.index(opt)
            values[opt] = args[i + 1] if i + 1 < len(args) else None
            del args[i:i + 2]
    dry_run = "--dry-run" in args
    args = [a for a in args if not a.startswith("--")]
    if len(args) != 1 or args[0] not in ("list", "check", "check-lists", "archive", "status", "render-status",
                                         "capacity", "wishes"):
        print(__doc__)
        return 2
    if args[0] == "capacity":
        return cmd_capacity()
    if args[0] == "wishes":
        return cmd_wishes(no_remote)
    if args[0] == "render-status":
        return cmd_render_status(write, no_remote)
    if args[0] == "status":
        return cmd_status()
    if args[0] == "archive":
        return cmd_archive(dry_run)
    if args[0] == "check-lists":
        return cmd_check_lists(annotate, values.get("--body-file"))
    if args[0] == "list":
        return cmd_list(no_remote)
    return cmd_check(no_remote, mine)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
